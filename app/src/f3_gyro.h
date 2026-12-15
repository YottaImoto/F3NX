// f3-nx: BOTW-style ZL-hold gyroscope aiming + Fallout 3 game-menu rows (gyro + pre-HUD post-filter).
#pragma once

namespace f3::gyro {

struct LookDelta {
  float yaw = 0.0f;
  float pitch = 0.0f;
};

// Radians, once per normal camera update. Never injected into the gamepad.
LookDelta ConsumeLook(bool allowed, bool invert_pitch);

// Installs the XamInputGetState hook and registers Fallout 3's Settings rows in the in-game menu.
void Init();

// Unhooks input and stops any active Switch SixAxis sensor cleanly on exit.
void Shutdown();

}  // namespace f3::gyro
