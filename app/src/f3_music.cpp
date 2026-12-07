// f3-nx (2026-12-07): the title music (Data\Music\Special\MainTitle.xma) over the intro movie and on into the game.
//
// Fallout 3's music manager (the 0x8259xxxx functions): one music sound handle at 0x8300DD54 and its state in
//   0x83136250 u32 flags: 1 loaded, 2 playing, 4 paused for a movie (sub_82595578 sets it, sub_825955B0 clears it),
//   0x83136264 u16 the music's type (8 the title music, 0xFFFF in a Play call: back to the location's music),
//   0x83136269 u8  set by New Game (sub_8254AEB8): the load's end does not restart the music (sub_82683230), and
//                  sub_82521078 stops the title music (Play(-1)) and starts the location's,
//   0x83136263 u8  the title music was started by the main menu (sub_82522838).
// Movie::Play (sub_8284E5A0) blocks its thread until the movie ends; with its flag (the caller's stack byte at +87) it
// pauses the music before (vtable +12 -> sub_82595578) and resumes it after (+16 -> sub_825955B0).
// What the logs showed: the title music went on under the intro movie, and when the background load ended
// (12:51:36) the audio thread opened MainTitle again from the start; it played to its end in the character editor.
//
// f3_music_movie_hold (on): while a movie plays, the music is paused (the game's own sub_82595578, if the movie's
// caller did not ask for it), a resume asked by another thread (the loader's sub_825955B0) waits for the movie's
// end, and after the movie the music is resumed only if it is not the title music of a New Game in progress (that
// one is stopped by the game itself, sub_82521078's Play(-1)). f3_music_trace (on): the music manager's calls with
// the state before and after and a guest backtrace, [f3 music] lines, at most 400.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/system/kernel_state.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>

extern "C" int RexCrashCurrentGuestBacktrace(uint32_t* out_addrs, int max_frames);

REXCVAR_DEFINE_BOOL(f3_music_movie_hold, true, "F3",
                    "Fallout 3: the music paused while a movie plays (the intro: the title music went on under it) and "
                    "a resume from another thread held until the movie's end; after it the title music of a New Game "
                    "stays paused until the game stops it. false: the game's own behaviour")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(f3_music_handle_settle, true, "F3",
                    "Fallout 3: the music's sound handle read \"not valid\" for a moment while the audio thread "
                    "replaced its entry in the sound map (1 ms); the music manager then started the title music again "
                    "without stopping the old one, which played on under the intro and the birth scene and doubled at "
                    "the main menu. On: a \"not valid\" music handle is checked again for up to 60 ms. false: as the "
                    "game does")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(f3_music_dumps, false, "F3",
                    "Fallout 3: [f3 music] dumps of the music's sound object every 2 s (diagnostics)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(f3_music_trace, false, "F3",
                    "Fallout 3: [f3 music] log lines for the music manager's play / stop / pause / resume calls and "
                    "Movie::Play (at most 400)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_82595940);  // Music::Play(type, path, flags)
REX_EXTERN(__imp__sub_825956A8);  // Music::Stop (release the handle)
REX_EXTERN(__imp__sub_82595738);  // Music::Start (play the loaded music; paused again if flag 4)
REX_EXTERN(__imp__sub_82595578);  // Music::PauseForMovie
REX_EXTERN(__imp__sub_825955B0);  // Music::ResumeAfterMovie
REX_EXTERN(__imp__sub_825955D0);  // Music::StopPlaying
REX_EXTERN(__imp__sub_8254AEB8);  // New Game
REX_EXTERN(__imp__sub_82521078);  // main menu close / music hand-over
REX_EXTERN(__imp__sub_8284E5A0);  // Movie::Play (blocking)
REX_EXTERN(__imp__sub_827F5720);  // Audio::CreateSound(out handle struct, audio, path, flags, 0)
REX_EXTERN(__imp__sub_827F5FC8);  // SoundHandle::IsValid (the handle in the audio's map)
REX_EXTERN(__imp__sub_827F59C8);  // SoundHandle::Play
REX_EXTERN(__imp__sub_827F5A78);  // SoundHandle::Pause
REX_EXTERN(__imp__sub_827F5AD8);  // SoundHandle::Stop
REX_EXTERN(__imp__sub_827F6020);  // SoundHandle::Release
REX_EXTERN(__imp__sub_82522838);  // StartMenu open (plays sTitleMusic)

namespace {

constexpr uint32_t kMusicFlags = 0x83136250u;
constexpr uint32_t kMusicType = 0x83136264u;
constexpr uint32_t kNewGameMusic = 0x83136269u;
constexpr uint32_t kTitleStarted = 0x83136263u;
constexpr uint32_t kMusicHandle = 0x8300DD54u;
constexpr uint32_t kTitleType = 8u;
constexpr uint32_t kPlaying = 2u, kMoviePaused = 4u;

std::atomic<int> g_lines{0};
std::atomic<int> g_movie_depth{0};
std::atomic<std::thread::id> g_movie_thread{};
std::atomic<bool> g_resume_held{false};

uint8_t* Guest(uint32_t va) {
  auto* ks = rex::system::kernel_state();
  if (!ks || !ks->memory() || va < 0x10000u) return nullptr;
  return ks->memory()->TranslateVirtual(va);
}
uint32_t Load32(uint32_t va) {
  const uint8_t* p = Guest(va);
  return p ? (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]) : 0xFFFFFFFFu;
}
uint32_t Load16(uint32_t va) {
  const uint8_t* p = Guest(va);
  return p ? (uint32_t(p[0]) << 8) | uint32_t(p[1]) : 0xFFFFu;
}
uint32_t Load8(uint32_t va) {
  const uint8_t* p = Guest(va);
  return p ? *p : 0xFFu;
}
std::string GuestString(uint32_t va) {
  std::string s;
  if (va < 0x10000u || va == 0xFFFFFFFFu) return s;
  const uint8_t* p = Guest(va);
  if (!p) return s;
  for (int i = 0; i < 120 && p[i]; ++i) {
    const char c = char(p[i]);
    if (c < 32 || c > 126) return std::string();
    s.push_back(c);
  }
  return s;
}

constexpr uint32_t kMusicEnabled = 0x83136268u;  // u8: 0 while the audio is not up (Play then makes no sound)

// v3: after the intro the music's type is 3 (none) with no handle, and the manager's update asks Play(3) every frame:
// not logged (it used the lines up in seconds).
bool Quiet() {
  const uint32_t handle = Load32(kMusicHandle);
  return Load16(kMusicType) == 3u && (Load32(kMusicFlags) & 3u) == 0 && (handle == 0 || handle == 0xFFFFFFFFu);
}
bool DumpOn() {
  static const bool on = REXCVAR_GET(f3_music_trace) && REXCVAR_GET(f3_music_dumps);
  return on && g_lines.load(std::memory_order_relaxed) < 2400;
}

bool Trace() {
  static const bool on = REXCVAR_GET(f3_music_trace);
  // v2: nothing while the music is off (at boot the menu asked for the title music every frame: the 400 lines were
  // gone before the main menu), and 2000 lines.
  return on && Load8(kMusicEnabled) != 0 && g_lines.load(std::memory_order_relaxed) < 2000 && !Quiet();
}
bool Hold() {
  static const bool on = REXCVAR_GET(f3_music_movie_hold);
  return on;
}

std::string State() {
  char buf[96];
  std::snprintf(buf, sizeof(buf), "flags %X type %u newgame %u title %u handle %08X state %u", Load32(kMusicFlags),
                Load16(kMusicType), Load8(kNewGameMusic), Load8(kTitleStarted), Load32(kMusicHandle),
                Load32(kMusicHandle + 8u));
  return buf;
}

void Log(const char* what, const std::string& detail, bool backtrace) {
  if (!Trace()) return;
  g_lines.fetch_add(1, std::memory_order_relaxed);
  if (!backtrace) {
    REXLOG_WARN("[f3 music] {} {}; {}", what, detail, State());
    return;
  }
  uint32_t f[8] = {};
  const int n = RexCrashCurrentGuestBacktrace(f, 8);
  REXLOG_WARN("[f3 music] {} {}; {}; movie {}; guest backtrace ({}): {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} "
              "{:08X}",
              what, detail, State(), g_movie_depth.load(), n, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
}

bool InOthersMovie() {
  return g_movie_depth.load(std::memory_order_acquire) > 0 &&
         g_movie_thread.load(std::memory_order_acquire) != std::this_thread::get_id();
}

}  // namespace

REX_HOOK_RAW(sub_82595940) {
  if (Trace()) {
    char d[200];
    const uint32_t type = ctx.r3.u32 & 0xFFFFu;
    std::snprintf(d, sizeof(d), "type %u path '%s' flags %u", type, GuestString(ctx.r4.u32).c_str(),
                  ctx.r5.u32 & 0xFFu);
    Log("Play", d, true);
  }
  __imp__sub_82595940(ctx, base);
  Log("Play ->", "r3 " + std::to_string(ctx.r3.u32), false);
}

REX_HOOK_RAW(sub_825956A8) {
  Log("Stop", "", true);
  __imp__sub_825956A8(ctx, base);
  Log("Stop ->", "", false);
}

REX_HOOK_RAW(sub_82595738) {
  Log("Start", "", true);
  __imp__sub_82595738(ctx, base);
  Log("Start ->", "", false);
}

REX_HOOK_RAW(sub_82595578) {
  Log("PauseForMovie", "", true);
  __imp__sub_82595578(ctx, base);
}

REX_HOOK_RAW(sub_825955B0) {
  if (Hold() && InOthersMovie()) {
    // The loader's resume under a movie: held until the movie's end (Movie::Play's hook below).
    g_resume_held.store(true, std::memory_order_release);
    Log("ResumeAfterMovie held (a movie is playing on another thread)", "", true);
    return;
  }
  Log("ResumeAfterMovie", "", true);
  __imp__sub_825955B0(ctx, base);
}

REX_HOOK_RAW(sub_825955D0) {
  Log("StopPlaying", "", true);
  __imp__sub_825955D0(ctx, base);
}

REX_HOOK_RAW(sub_8254AEB8) {
  Log("NewGame", "", true);
  __imp__sub_8254AEB8(ctx, base);
  Log("NewGame ->", "", false);
}

REX_HOOK_RAW(sub_82521078) {
  // Called often: only while the New Game flag is set (its Play(-1) branch).
  const bool interesting = Load8(kNewGameMusic) != 0;
  if (interesting) Log("MenuMusicHandOver", "", true);
  __imp__sub_82521078(ctx, base);
  if (interesting) Log("MenuMusicHandOver ->", "", false);
}

REX_HOOK_RAW(sub_8284E5A0) {
  const uint32_t r3 = ctx.r3.u32, r4 = ctx.r4.u32, r5 = ctx.r5.u32, r6 = ctx.r6.u32, r7 = ctx.r7.u32,
                 r8 = ctx.r8.u32, r9 = ctx.r9.u32, r10 = ctx.r10.u32;
  const uint32_t movie_music_flag = Load8(ctx.r1.u32 + 87u);
  if (Trace()) {
    char d[260];
    std::snprintf(d, sizeof(d), "r4 %08X '%s' r5 %08X r6 %08X r7 %08X r8 %08X r9 %08X flag1 %u flag2 (pause music) %u",
                  r4, GuestString(r4).c_str(), r5, r6, r7, r8, r9, r10 & 0xFFu, movie_music_flag);
    Log("Movie::Play", d, true);
  }
  bool paused_here = false;
  if (Hold() && g_movie_depth.load() == 0) {
    const uint32_t flags = Load32(kMusicFlags);
    if (!movie_music_flag && (flags & kPlaying) && !(flags & kMoviePaused)) {
      __imp__sub_82595578(ctx, base);
      paused_here = true;
      Log("Movie::Play: music paused for the movie (f3_music_movie_hold)", "", false);
    }
  }
  g_movie_thread.store(std::this_thread::get_id(), std::memory_order_release);
  g_movie_depth.fetch_add(1, std::memory_order_acq_rel);
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  ctx.r7.u64 = r7;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  __imp__sub_8284E5A0(ctx, base);
  const uint64_t result = ctx.r3.u64;
  const bool last = g_movie_depth.fetch_sub(1, std::memory_order_acq_rel) == 1;
  if (Hold() && last) {
    const bool held = g_resume_held.exchange(false, std::memory_order_acq_rel);
    const uint32_t flags = Load32(kMusicFlags);
    const bool new_game_title = Load16(kMusicType) == kTitleType && Load8(kNewGameMusic) != 0;
    if ((paused_here || held) && (flags & kMoviePaused)) {
      if (new_game_title) {
        Log("Movie::Play end: the title music of a New Game stays paused (the game stops it)", "", false);
      } else {
        __imp__sub_825955B0(ctx, base);
        Log("Movie::Play end: music resumed", held ? "(a held resume)" : "", false);
      }
    }
  }
  ctx.r3.u64 = result;
  Log("Movie::Play ->", "r3 " + std::to_string(uint32_t(result)), false);
}

// v2 (2026-12-07): the sound-handle operations on the music's handle (0x8300DD54) and the sound creation, to find
// where the title music's sound is lost without being stopped (the pause menu during the birth scene started a
// second title music over the first).
namespace {
bool IsMusicHandle(uint32_t va) { return va == kMusicHandle; }
std::atomic<int> g_invalid_lines{0};

// v3: the sound object behind the music's handle. BSAudioManager (0x83153DC0) keeps its sounds in a NiTPointerMap at
// +100 (+4 hash size, +8 buckets; an item: +0 next, +4 key, +8 the sound); BSAudioManager::ProcessSoundUpdates takes a
// sound out of it when the sound says it is done. The title music's handle 3 went out of the map 3 s after New Game
// while the music went on: these dumps show whether its object still lives (and changes) after that.
constexpr uint32_t kAudioSoundMap = 0x83153DC0u + 100u;
uint32_t FindSound(uint32_t id) {
  const uint32_t size = Load32(kAudioSoundMap + 4u), table = Load32(kAudioSoundMap + 8u);
  if (!size || size > 4096u || !Guest(table)) return 0;
  for (uint32_t b = 0; b < size; ++b) {
    uint32_t item = Load32(table + 4u * b);
    for (int n = 0; item && item != 0xFFFFFFFFu && n < 64; ++n) {
      if (Load32(item + 4u) == id) return Load32(item + 8u);
      item = Load32(item);
    }
  }
  return 0;
}
std::string Words(uint32_t va, int count) {
  std::string s;
  char w[12];
  for (int i = 0; i < count; ++i) {
    std::snprintf(w, sizeof(w), i % 8 == 0 ? " |%08X" : " %08X", Load32(va + 4u * uint32_t(i)));
    s += w;
  }
  return s;
}
struct Watched {
  std::atomic<uint32_t> object{0};
  std::atomic<uint32_t> id{0};
  std::atomic<int> dumps{0};
  const char *label = "";
  uint64_t last_ms = 0;
};
Watched g_watch[3];  // 0: the live music sound, 1: out of the map, 2: released by the music manager
std::atomic<uint32_t> g_live_id{0xFFFFFFFFu};

uint64_t NowMs() {
  return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}
void Dump(const char *label, uint32_t id, uint32_t object) {
  if (!DumpOn() || !object) return;
  g_lines.fetch_add(1, std::memory_order_relaxed);
  REXLOG_WARN("[f3 music] sound {} id {} object {:08X}:{}", label, id, object, Words(object, 48));
}
void Watch(int slot, const char *label, uint32_t id, uint32_t object) {
  if (!object) return;
  g_watch[slot].label = label;
  g_watch[slot].id.store(id);
  g_watch[slot].object.store(object);
  g_watch[slot].dumps.store(0);
  g_watch[slot].last_ms = NowMs();
  Dump(label, id, object);
}
void DumpWatched() {
  const uint64_t now = NowMs();
  for (auto &w : g_watch) {
    const uint32_t object = w.object.load();
    if (!object || now - w.last_ms < 2000) continue;
    w.last_ms = now;
    if (w.dumps.fetch_add(1) >= 25) continue;
    Dump(w.label, w.id.load(), object);
  }
}
}  // namespace

REX_HOOK_RAW(sub_827F5720) {
  const uint32_t out = ctx.r3.u32;
  const std::string path = Trace() ? GuestString(ctx.r5.u32) : std::string();
  const uint32_t flags = ctx.r6.u32;
  __imp__sub_827F5720(ctx, base);
  if (Trace() && path.find("Music") != std::string::npos) {
    char d[220];
    std::snprintf(d, sizeof(d), "'%s' flags %X -> handle %08X", path.c_str(), flags, Load32(out));
    Log("CreateSound", d, true);
  }
}

REX_HOOK_RAW(sub_827F5FC8) {
  const uint32_t h = ctx.r3.u32;
  const uint32_t id = IsMusicHandle(h) ? Load32(h) : 0xFFFFFFFFu;
  __imp__sub_827F5FC8(ctx, base);
  // v4 (2026-12-07): the fix. The log of 14:05-14:06: the title music's handle 3 read "not valid" at 14:05:43.806 and
  // valid again at .807 (another object under id 3, the same sound's flags 0x800921), the same at 14:06:04.006; at
  // 14:06:20.073 the miss fell in the manager's per-frame update (sub_82595E88), which started a second title music
  // (Play -> its Stop found the old handle not valid and stopped nothing). Its XMA context (FFCA6040) was never
  // released all session: the first one played on under the intro, the birth scene and doubled at the main menu.
  static const bool settle = REXCVAR_GET(f3_music_handle_settle);
  // A handle that stayed not valid for the whole 60 ms (its music really ended) is not waited for again: the manager
  // may keep it for frames until it plays the next music.
  static std::atomic<uint32_t> ended_id{0xFFFFFFFFu};
  if (settle && IsMusicHandle(h) && (ctx.r3.u32 & 0xFFu) == 0 && id != 0 && id != 0xFFFFFFFFu &&
      ended_id.load(std::memory_order_relaxed) != id) {
    ended_id.store(id, std::memory_order_relaxed);
    for (int ms = 1; ms <= 60; ++ms) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      ctx.r3.u64 = h;
      __imp__sub_827F5FC8(ctx, base);
      if (ctx.r3.u32 & 0xFFu) {
        ended_id.store(0xFFFFFFFFu, std::memory_order_relaxed);
        static std::atomic<int> settled{0};
        if (settled.fetch_add(1) < 50)
          REXLOG_WARN("[f3 music] the music's handle {} was not valid for a moment (valid again after {} ms): kept "
                      "(f3_music_handle_settle)", id, ms);
        break;
      }
    }
  }
  if (!IsMusicHandle(h) || id == 0xFFFFFFFFu || id == 0) return;
  const bool valid = (ctx.r3.u32 & 0xFFu) != 0;
  if (!valid && Trace() && !DumpOn() && g_invalid_lines.fetch_add(1) < 40)
    Log("music handle NOT VALID after 60 ms (the music ended)", "id " + std::to_string(id), true);
  if (!DumpOn()) return;
  DumpWatched();
  if (!Trace()) return;
  if (valid && g_live_id.exchange(id) != id) Watch(0, "live (music handle)", id, FindSound(id));
  if (!valid && g_invalid_lines.fetch_add(1) < 40) {
    Log("music handle NOT VALID (not in the audio's map)", "id " + std::to_string(id), true);
    if (g_watch[0].id.load() == id && g_watch[0].object.load()) {
      Watch(1, "OUT OF THE MAP (was the music)", id, g_watch[0].object.load());
      g_watch[0].object.store(0);
      g_live_id.store(0xFFFFFFFFu);
    }
  }
}

REX_HOOK_RAW(sub_827F59C8) {
  if (IsMusicHandle(ctx.r3.u32)) Log("handle Play", "", true);
  __imp__sub_827F59C8(ctx, base);
}
REX_HOOK_RAW(sub_827F5A78) {
  if (IsMusicHandle(ctx.r3.u32)) Log("handle Pause", "", true);
  __imp__sub_827F5A78(ctx, base);
}
REX_HOOK_RAW(sub_827F5AD8) {
  if (IsMusicHandle(ctx.r3.u32)) Log("handle Stop", "", true);
  __imp__sub_827F5AD8(ctx, base);
}
REX_HOOK_RAW(sub_827F6020) {
  const bool music = IsMusicHandle(ctx.r3.u32);
  if (music) {
    Log("handle Release", "", true);
    const uint32_t id = Load32(ctx.r3.u32);
    Watch(2, "RELEASED by the music manager", id, FindSound(id));
    if (g_watch[0].id.load() == id) g_watch[0].object.store(0);
    g_live_id.store(0xFFFFFFFFu);
  }
  __imp__sub_827F6020(ctx, base);
  if (music) Log("handle Release ->", "r3 " + std::to_string(ctx.r3.u32 & 0xFFu), false);
}
REX_HOOK_RAW(sub_82522838) {
  Log("StartMenu open", "r4 " + std::to_string(ctx.r4.u32), true);
  __imp__sub_82522838(ctx, base);
  Log("StartMenu open ->", "", false);
}
