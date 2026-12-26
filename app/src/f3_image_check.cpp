// f3-nx 1.0.0: is the player's default.xex the build the NRO was recompiled from?
//
// The NRO carries the game's code recompiled ahead of time, but loads the game's data sections from the player's own
// default.xex (and applies a default.xexp next to it, if there is one). Dumps of other regions are fine when their code
// is the same build (their texts, languages and data files are their own); a different build (another executable,
// a title update's default.xexp) would crash at some random point later. Here, right after the XEX is loaded and before
// any game thread runs, the code range of the loaded image is hashed in 64 KB blocks and compared with the recompiled
// build's (f3_image_fingerprint.h, tools/f3_image_fingerprint.py). A few blocks may differ (import thunks the loader
// writes); a different build differs nearly everywhere. Then the player gets a message on screen and the NRO exits.
#include "f3_image_check.h"

#include "f3_image_fingerprint.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include <fmt/format.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <rex/system.h>

#if defined(__SWITCH__)
#include <switch.h>
#endif

REXCVAR_DEFINE_BOOL(f3_image_check, true, "F3",
                    "Check at start that default.xex (and a default.xexp next to it) is the game build the NRO was "
                    "recompiled from, and say so on screen instead of crashing later when it is not")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace f3::image_check {
namespace {

namespace fp = f3::image_fingerprint;
namespace fs = std::filesystem;

// The execution info's version of the recompiled executable (the 2009 patch 1.5).
constexpr uint32_t kSupportedVersion = 0x00000301;

uint64_t Fnv1a64(const uint8_t *p, size_t n) {
  uint64_t h = 0xCBF29CE484222325ull;
  for (size_t i = 0; i < n; ++i) {
    h ^= p[i];
    h *= 0x100000001B3ull;
  }
  return h;
}

uint32_t Be32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

// The execution info of the XEX header (media ID, version, title ID), read from the file itself.
struct XexInfo {
  bool ok = false;
  uint32_t media_id = 0, version = 0, title_id = 0;
};

XexInfo ReadXexInfo(const fs::path &path) {
  XexInfo info;
  FILE *f = std::fopen(path.string().c_str(), "rb");
  if (!f) return info;
  static uint8_t buf[0x10000];
  const size_t n = std::fread(buf, 1, sizeof(buf), f);
  std::fclose(f);
  if (n < 24 || buf[0] != 'X' || buf[1] != 'E' || buf[2] != 'X' || buf[3] != '2') return info;
  const uint32_t count = Be32(buf + 20);
  for (uint32_t i = 0; i < count && 32 + i * 8 <= n; ++i) {
    const uint32_t key = Be32(buf + 24 + i * 8), value = Be32(buf + 28 + i * 8);
    if (key == 0x00040006 && value + 16 <= n) {
      info.ok = true;
      info.media_id = Be32(buf + value);
      info.version = Be32(buf + value + 4);
      info.title_id = Be32(buf + value + 12);
    }
  }
  return info;
}

[[noreturn]] void Refuse(const std::string &screen, const std::string &details) {
  REXLOG_ERROR("[f3 image] {} | {}", screen, details);
  std::fprintf(stderr, "[f3 image] %s | %s\n", screen.c_str(), details.c_str());
  std::fflush(stderr);
#if defined(__SWITCH__)
  ErrorApplicationConfig c;
  if (R_SUCCEEDED(errorApplicationCreate(&c, screen.c_str(), (screen + "\n\n" + details).c_str())))
    errorApplicationShow(&c);
#else
  rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Error, screen + "\n\n" + details);
#endif
  std::_Exit(1);
}

bool HasEntryCaseInsensitive(const fs::path &dir, const char *target_lower, bool want_dir) {
  std::error_code ec;
  fs::directory_iterator it(dir, ec);
  if (ec) return false;
  for (const auto &entry : it) {
    std::string name = entry.path().filename().string();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (name != target_lower) continue;
    std::error_code type_ec;
    if (want_dir ? entry.is_directory(type_ec) : entry.is_regular_file(type_ec)) return true;
  }
  return false;
}

void CheckGameRootFiles(const fs::path &root) {
  std::error_code ec;
  if (root.empty() || !fs::is_directory(root, ec)) return;

  const bool has_ini = HasEntryCaseInsensitive(root, "fallout.ini", /*want_dir=*/false);
  const bool has_data = HasEntryCaseInsensitive(root, "data", /*want_dir=*/true);
  if (has_ini && has_data) return;

  std::string screen;
  if (!has_ini && !has_data) {
    screen = "Fallout 3 (f3-nx): Fallout.ini and the Data folder are missing from game_root/. Copy default.xex, "
             "Fallout.ini, and the Data folder from the root of your Xbox 360 disc into sdmc:/switch/f3nx/game_root/.";
  } else if (!has_ini) {
    screen = "Fallout 3 (f3-nx): Fallout.ini is missing from game_root/. Without it, Fallout 3 fails with a disc "
             "read error. Copy Fallout.ini from the root of your Xbox 360 disc next to default.xex in "
             "sdmc:/switch/f3nx/game_root/.";
  } else {
    screen = "Fallout 3 (f3-nx): the Data folder is missing from game_root/. Copy the Data folder from the root of "
             "your Xbox 360 disc next to default.xex in sdmc:/switch/f3nx/game_root/.";
  }
  Refuse(screen, fmt::format("Checked game_root path: {}", root.string()));
}

void VerifyXexImage(rex::Runtime *runtime, const fs::path &root) {
  std::error_code ec;
  const bool has_patch = !root.empty() && fs::exists(root / "default.xexp", ec);
  const XexInfo xex = ReadXexInfo(root / "default.xex");

  constexpr size_t kCount = sizeof(fp::kBlocks) / sizeof(fp::kBlocks[0]);
  size_t differ = 0, first = kCount;
  for (size_t i = 0; i < kCount; ++i) {
    const uint32_t va = fp::kCodeBegin + uint32_t(i) * fp::kBlock;
    const uint32_t n = std::min<uint32_t>(fp::kBlock, fp::kCodeEnd - va);
    const uint8_t *p = runtime->memory()->TranslateVirtual<const uint8_t *>(va);
    if (!p || Fnv1a64(p, n) != fp::kBlocks[i]) {
      ++differ;
      if (first == kCount) first = i;
    }
  }
  const std::string which =
      xex.ok ? fmt::format("title {:08X}, media ID {:08X}, version {:08X}", xex.title_id, xex.media_id, xex.version)
             : std::string("default.xex header not readable");
  REXLOG_INFO("[f3 image] {}{}: {} of {} code blocks differ from the recompiled build (media ID {:08X})", which,
              has_patch ? ", with default.xexp" : "", differ, kCount, F3NX_SUPPORTED_MEDIA_ID);
  // A different build differs nearly everywhere; a handful of blocks are the loader's own writes (import thunks).
  if (differ * 10 <= kCount) return;

  std::string screen;
  // The recompiled build is the 2009-03-27 executable (the patch 1.5 / title update 3 era, media ID 66420EB4).
  if (has_patch) {
    screen = fmt::format("Fallout 3 (f3-nx): default.xex together with the default.xexp next to it is a different "
                         "build of the game than the port (media ID {:08X}). Try without default.xexp, and please "
                         "report your media ID on GitHub.",
                         F3NX_SUPPORTED_MEDIA_ID);
  } else if (xex.ok && xex.media_id == F3NX_SUPPORTED_MEDIA_ID && xex.version < kSupportedVersion) {
    // f3-nx 1.0.1 (a player's report): the same disc's own executable (version 1), without the title update: the same
    // media ID, so the message above said "different build (66420EB4); made from 66420EB4".
    // f3-nx 1.0.2: the NRO converts this executable itself (f3_tu3_convert.cpp); here only when that did not apply
    // (another version 1 image, f3_tu3_convert = false, or an NRO built without the patch).
    screen = fmt::format("Fallout 3 (f3-nx): this default.xex is the disc's own executable (version {:X}), without the "
                         "title update the port is made from (title update 3, version {:X}), and the port's built-in "
                         "conversion did not apply to it (the log says why). Put the update's "
                         "default.xexp next to default.xex (the update is a TU_ file in your Xbox 360's Cache), or "
                         "use a default.xex with the update applied.",
                         xex.version, kSupportedVersion);
  } else {
    screen = fmt::format("Fallout 3 (f3-nx): this default.xex is a different build of the game (media ID {:08X}); "
                         "the port is made from media ID {:08X}, the 2009 (patch 1.5) executable. An older disc may "
                         "match it with its title update's default.xexp next to default.xex. Please report your "
                         "media ID on GitHub.",
                         xex.media_id, F3NX_SUPPORTED_MEDIA_ID);
  }
  Refuse(screen, fmt::format("{}; {} of {} code blocks differ (first at {:08X}). To start anyway: "
                             "f3_image_check = false in f3nx.toml (it will most likely crash).",
                             which, differ, kCount, fp::kCodeBegin + uint32_t(first) * fp::kBlock));
}

}  // namespace

void Verify(rex::Runtime *runtime) {
  if (!runtime || !runtime->memory()) return;
  const fs::path root = runtime->game_data_root();
  if (REXCVAR_GET(f3_image_check)) {
    VerifyXexImage(runtime, root);
  }
  CheckGameRootFiles(root);
}

}  // namespace f3::image_check
