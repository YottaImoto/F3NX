// Player 1 input arms the sensor. The normal gameplay camera consumes angular
// displacement directly, independently of the right stick and its dead zone.
#include "f3_gyro.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>

#include <rex/cvar.h>
#include <rex/input/input.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ui/imgui_dialog.h>

#if REX_PLATFORM_SWITCH
#include <switch.h>
#endif

// Live gyroscope settings (editable in f3nx.toml and in-game via menu -> Controls).
REXCVAR_DEFINE_INT32(f3_gyro_mode, 1, "F3",
                     "Switch gyroscope aiming (live): 0 = Off, 1 = ZL Aim, 2 = Always On")
    .range(0, 2);
REXCVAR_DEFINE_INT32(f3_gyro_sensitivity, 10, "F3",
                     "Switch gyroscope sensitivity (live): 2 (20%) to 30 (300%), default 10 (100%)")
    .range(2, 30);
REXCVAR_DEFINE_INT32(f3_gyro_axis, 1, "F3",
                     "Switch gyroscope horizontal axis (live): 0 = Auto (gravity-aligned), 1 = Yaw, 2 = Roll")
    .range(0, 2);
REXCVAR_DEFINE_BOOL(f3_gyro_invert_x, false, "F3", "Invert gyroscope horizontal axis (live)");
REXCVAR_DEFINE_BOOL(f3_gyro_invert_y, false, "F3", "Invert gyroscope vertical axis (live)");

namespace rex::kernel::xam {
extern void (*g_after_input_state)(uint32_t user, void* state);
}  // namespace rex::kernel::xam

namespace f3::gyro {
namespace {

#if REX_PLATFORM_SWITCH
constexpr float kTwoPi = 6.283185307f;

// Natural real-world sensitivity (RWS) at 100% (f3_gyro_sensitivity = 10):
// Rotating Switch 30 deg -> ~75 deg horizontal / ~60 deg vertical in-game.
constexpr float kBaseRwsX = 2.5f;
constexpr float kBaseRwsY = 2.0f;
constexpr float kSampleDtSec = 1.0f / 200.0f;        // Switch SixAxis ring buffer runs at 200 Hz (5 ms/sample)
constexpr float kGyroNoiseDeadband = 0.0025f;        // ~0.9 deg/s resting-hand noise floor
constexpr uint8_t kAimTriggerThreshold = 30;

struct SwitchSensor {
  std::mutex mutex;
  bool started = false;
  HidNpadIdType npad_id = HidNpadIdType_Handheld;
  HidNpadStyleTag style = HidNpadStyleTag_NpadHandheld;
  HidSixAxisSensorHandle handles[2] = {};
  int handle_count = 0;
  int active_idx = 0;  // 1 (Right Joy-Con) for JoyDual, 0 otherwise
  uint64_t last_sample = 0;
  bool have_sample = false;
  // Project gravity onto the plane perpendicular to local pitch.
  float up_y = 0.0f, up_z = 0.0f;
  bool have_reference = false, holding_reference = false;
  using Clock = std::chrono::steady_clock;
  Clock::time_point last_input{}, last_camera{};
  bool armed = false;
  bool primed = false;

  void ResetAimLocked() {
    armed = primed = have_reference = false;
    have_sample = false;
  }

  void StopLocked() {
    if (!started)
      return;
    for (int i = 0; i < handle_count; ++i)
      hidStopSixAxisSensor(handles[i]);
    started = false;
    handle_count = 0;
    active_idx = 0;
    ResetAimLocked();
  }

  bool SelectControllerLocked(HidNpadIdType& out_id, HidNpadStyleTag& out_style, int& out_count, int& out_idx) {
    const uint32_t hh = hidGetNpadStyleSet(HidNpadIdType_Handheld);
    if (hh & HidNpadStyleTag_NpadHandheld) {
      out_id = HidNpadIdType_Handheld;
      out_style = HidNpadStyleTag_NpadHandheld;
      out_count = 1;
      out_idx = 0;
      return true;
    }
    const uint32_t p1 = hidGetNpadStyleSet(HidNpadIdType_No1);
    if (p1 & HidNpadStyleTag_NpadFullKey) {
      out_id = HidNpadIdType_No1;
      out_style = HidNpadStyleTag_NpadFullKey;
      out_count = 1;
      out_idx = 0;
      return true;
    }
    if (p1 & HidNpadStyleTag_NpadJoyDual) {
      out_id = HidNpadIdType_No1;
      out_style = HidNpadStyleTag_NpadJoyDual;
      out_count = 2;
      out_idx = 1;
      return true;
    }
    if (p1 & HidNpadStyleTag_NpadJoyRight) {
      out_id = HidNpadIdType_No1;
      out_style = HidNpadStyleTag_NpadJoyRight;
      out_count = 1;
      out_idx = 0;
      return true;
    }
    if (p1 & HidNpadStyleTag_NpadJoyLeft) {
      out_id = HidNpadIdType_No1;
      out_style = HidNpadStyleTag_NpadJoyLeft;
      out_count = 1;
      out_idx = 0;
      return true;
    }
    return false;
  }

  bool EnsureStartedLocked() {
    HidNpadIdType want_id = HidNpadIdType_Handheld;
    HidNpadStyleTag want_style = HidNpadStyleTag_NpadHandheld;
    int want_count = 0;
    int want_idx = 0;
    if (!SelectControllerLocked(want_id, want_style, want_count, want_idx)) {
      StopLocked();
      return false;
    }
    if (started && npad_id == want_id && style == want_style)
      return true;

    // A replacement controller starts a new sample sequence.
    const bool keep_armed = armed;
    StopLocked();
    armed = keep_armed;
    HidSixAxisSensorHandle tmp[2] = {};
    const Result rc = hidGetSixAxisSensorHandles(tmp, want_count, want_id, want_style);
    if (R_FAILED(rc)) {
      REXLOG_WARN("[f3 gyro] hidGetSixAxisSensorHandles failed (id={}, style=0x{:X}): 0x{:08X}",
                  int(want_id), uint32_t(want_style), rc);
      return false;
    }
    for (int i = 0; i < want_count; ++i)
      hidStartSixAxisSensor(tmp[i]);

    npad_id = want_id;
    style = want_style;
    handle_count = want_count;
    active_idx = want_idx < want_count ? want_idx : 0;
    for (int i = 0; i < want_count; ++i)
      handles[i] = tmp[i];
    started = true;
    have_sample = false;
    REXLOG_INFO("[f3 gyro] SixAxis started (id={}, style=0x{:X}, handles={}, active={})",
                int(npad_id), uint32_t(style), handle_count, active_idx);
    return true;
  }

  // Integrates all unread 200 Hz SixAxis samples into exact angular displacement (revolutions).
  bool ReadDeltaRevolutionsLocked(float& out_drev_right, float& out_drev_up) {
    out_drev_right = 0.0f;
    out_drev_up = 0.0f;
    if (!EnsureStartedLocked())
      return false;

    HidSixAxisSensorState states[17];
    const size_t total = hidGetSixAxisSensorStates(handles[active_idx], states, 17);
    if (total == 0)
      return false;
    if (have_sample && states[0].sampling_number < last_sample) {
      // The sensor restarted even though the pad style did not change.
      primed = have_reference = have_sample = false;
    }

    float sum_wx = 0.0f, sum_wy = 0.0f, sum_wz = 0.0f;
    int count = 0;
    for (size_t i = 0; i < total; ++i) {
      if (have_sample && states[i].sampling_number <= last_sample)
        break;
      sum_wx += states[i].angular_velocity.x;
      sum_wy += states[i].angular_velocity.y;
      sum_wz += states[i].angular_velocity.z;
      ++count;
    }
    last_sample = states[0].sampling_number;
    have_sample = true;

    const int axis = std::clamp(int(REXCVAR_GET(f3_gyro_axis)), 0, 2);
    if (axis == 0 && (!have_reference || !holding_reference)) {
      // Capture only the newest pose on ZL. Older samples may predate the press.
      const auto& a = states[0].acceleration;
      const float yz = std::sqrt(a.y * a.y + a.z * a.z);
      const float mag2 = a.x * a.x + yz * yz;
      if (mag2 > 0.55f * 0.55f && mag2 < 1.65f * 1.65f && yz > 0.1f) {
        const float y = -a.y / yz, z = -a.z / yz;
        if (!have_reference || y * up_y + z * up_z < -0.99f) {
          up_y = y;
          up_z = z;
        } else if (count > 0) {
          up_y += (y - up_y) * 0.14f;
          up_z += (z - up_z) * 0.14f;
          const float norm = std::sqrt(up_y * up_y + up_z * up_z);
          up_y /= norm;
          up_z /= norm;
        }
        have_reference = true;
      }
      if (!have_reference)
        return false;
    }
    if (axis != 0)
      have_reference = false;
    if (count == 0)
      return true;

    const float inv_count = 1.0f / float(count);
    const float avg_wx = sum_wx * inv_count;
    const float avg_wy = sum_wy * inv_count;
    const float avg_wz = sum_wz * inv_count;
    float rate_right = 0.0f;
    if (axis == 1)
      rate_right = -avg_wy;
    else if (axis == 2)
      rate_right = -avg_wz;
    else
      rate_right = -(avg_wy * up_y + avg_wz * up_z);
    float rate_up = avg_wx;

    // Smooth resting-hand deadband (~0.9 deg/s): eliminates stationary micro-jitter without any threshold cliff.
    const float rmag = std::sqrt(rate_right * rate_right + rate_up * rate_up);
    if (rmag <= kGyroNoiseDeadband)
      return true;
    const float clean = (rmag - kGyroNoiseDeadband) / rmag;
    const float integrated_dt = float(std::min(count, 16)) * kSampleDtSec;
    out_drev_right = rate_right * clean * integrated_dt;
    out_drev_up = rate_up * clean * integrated_dt;
    return true;
  }
};

SwitchSensor g_sensor;

#endif  // REX_PLATFORM_SWITCH

void AfterInputState(uint32_t user, void* raw_state) {
#if REX_PLATFORM_SWITCH
  if (user != 0 || !raw_state)
    return;
  const auto* state = static_cast<rex::input::X_INPUT_STATE*>(raw_state);
  const int mode = REXCVAR_GET(f3_gyro_mode);
  const bool active = mode == 2 || (mode == 1 && state->gamepad.left_trigger >= kAimTriggerThreshold);
  std::lock_guard<std::mutex> lock(g_sensor.mutex);
  if (!active || rex::ui::GameInputBlocked()) {
    g_sensor.ResetAimLocked();
    return;
  }
  const auto now = SwitchSensor::Clock::now();
  if (!g_sensor.armed || g_sensor.holding_reference != (mode == 1) ||
      now - g_sensor.last_input > std::chrono::milliseconds(150)) {
    g_sensor.ResetAimLocked();
    g_sensor.armed = true;
    g_sensor.holding_reference = mode == 1;
    // Establish the initial pose and drain all samples from before the press.
    float x, y;
    g_sensor.primed = g_sensor.ReadDeltaRevolutionsLocked(x, y);
    g_sensor.last_camera = now;
  }
  g_sensor.last_input = now;
#else
  (void)user;
  (void)raw_state;
#endif
}

}  // namespace

LookDelta ConsumeLook(bool allowed, bool invert_pitch) {
#if REX_PLATFORM_SWITCH
  std::lock_guard<std::mutex> lock(g_sensor.mutex);
  if (!g_sensor.armed)
    return {};
  const auto now = SwitchSensor::Clock::now();
  if (!allowed || rex::ui::GameInputBlocked() || REXCVAR_GET(f3_gyro_mode) == 0 ||
      now - g_sensor.last_input > std::chrono::milliseconds(150)) {
    g_sensor.primed = false;
    return {};
  }
  // Drain a stale ring after a cutscene, pause, or loss of the controller.
  const bool stale = now - g_sensor.last_camera > std::chrono::milliseconds(100);
  g_sensor.last_camera = now;
  float right, up;
  if (!g_sensor.ReadDeltaRevolutionsLocked(right, up)) {
    g_sensor.primed = false;
    return {};
  }
  if (!g_sensor.primed || stale) {
    g_sensor.primed = true;
    return {};
  }
  const float radians = kTwoPi * (float(REXCVAR_GET(f3_gyro_sensitivity)) * 0.1f);
  // TU3 negates positive stick Y before applying the game's invert-Y option.
  const float yaw = right * radians * kBaseRwsX;
  const float pitch = up * radians * kBaseRwsY;
  return {REXCVAR_GET(f3_gyro_invert_x) ? -yaw : yaw,
          invert_pitch != bool(REXCVAR_GET(f3_gyro_invert_y)) ? pitch : -pitch};
#else
  (void)allowed;
  (void)invert_pitch;
  return {};
#endif
}

void Init() {
  rex::kernel::xam::g_after_input_state = &AfterInputState;
  REXLOG_INFO("[f3 gyro] initialized (direct camera radians; mode={}, sens={}%, axis={})",
              int(REXCVAR_GET(f3_gyro_mode)), int(REXCVAR_GET(f3_gyro_sensitivity)) * 10,
              int(REXCVAR_GET(f3_gyro_axis)));
}

void Shutdown() {
  if (rex::kernel::xam::g_after_input_state == &AfterInputState)
    rex::kernel::xam::g_after_input_state = nullptr;
#if REX_PLATFORM_SWITCH
  std::lock_guard<std::mutex> lock(g_sensor.mutex);
  g_sensor.ResetAimLocked();
  g_sensor.StopLocked();
#endif
}

}  // namespace f3::gyro
