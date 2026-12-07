// f3-nx 1.0.2: a disc's own default.xex (version 1) turned into title update 3's (version 301) at load.
//
// The NRO is recompiled from title update 3's executable. A dump of a disc alone has the disc's executable: the same
// media ID (66420EB4), but other code and data addresses, so the port refused it (f3_image_check.cpp) and the player
// had to find title update 3's default.xexp in an Xbox 360's Cache. Now the NRO carries what the update would do:
// title update 3's XEX header and a zstd patch of its raw image made against the disc's raw image ("patch from": the
// disc's image is the dictionary), made by tools/f3_make_tu3_patch.py from the two executables (app/assets/; nothing
// of the game is in the repository, the patch alone is useless without the disc's executable).
//
// The loader calls this for an XEX with no default.xexp beside it, after the image is read and before its imports are
// resolved (UserModule::SetXexConverter, XexModule::ReplaceHeaderAndImage). Only the disc's executable of this title
// and media ID, version 1, whose raw image has the hash the patch was made against, is converted; the result is
// checked against title update 3's hash before anything is replaced. Everything else loads as before.
#include "f3_tu3_convert.h"

#include <cstdint>
#include <cstring>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/user_module.h>
#include <rex/system/xex_module.h>

#define ZSTD_STATIC_LINKING_ONLY  // ZSTD_DCtx_loadDictionary_advanced (a raw-content dictionary)
#include <xxhash.h>
#include <zstd.h>

REXCVAR_DEFINE_BOOL(f3_tu3_convert, true, "F3",
                    "Turn a disc's own default.xex (version 1, with no default.xexp beside it) into title update 3's "
                    "executable at load, the build the port is made from")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(F3_TU3_PATCH_FILE)
// The patch (tools/f3_make_tu3_patch.py's output) in the NRO's read-only data.
__asm__(".section .rodata\n"
        ".balign 16\n"
        ".global f3_tu3_patch_begin\n"
        "f3_tu3_patch_begin:\n"
        ".incbin \"" F3_TU3_PATCH_FILE "\"\n"
        ".global f3_tu3_patch_end\n"
        "f3_tu3_patch_end:\n"
        ".previous\n");
extern "C" const uint8_t f3_tu3_patch_begin[];
extern "C" const uint8_t f3_tu3_patch_end[];
#endif

namespace f3::tu3_convert {
namespace {

constexpr uint32_t kTitleId = 0x425307D5;
constexpr uint32_t kMediaId = 0x66420EB4;
constexpr uint32_t kDiscVersion = 0x00000001;

#pragma pack(push, 1)
struct PatchHeader {  // little-endian, as tools/f3_make_tu3_patch.py packs it ('<4sIIIQQIII')
  char magic[4];      // "F3T3"
  uint32_t format;    // 1
  uint32_t disc_image_size, tu3_image_size;
  uint64_t disc_image_hash, tu3_image_hash;  // XXH3-64
  uint32_t tu3_header_size, header_zst_size, image_patch_size;
};
#pragma pack(pop)
static_assert(sizeof(PatchHeader) == 44);

bool Convert(rex::runtime::XexModule *module) {
#if !defined(F3_TU3_PATCH_FILE)
  (void)module;
  return false;
#else
  if (!REXCVAR_GET(f3_tu3_convert) || !module) return false;
  const auto *exec = module->opt_execution_info();
  if (!exec || uint32_t(exec->title_id) != kTitleId || uint32_t(exec->media_id) != kMediaId ||
      uint32_t(exec->version_value) != kDiscVersion) {
    return false;  // not the disc's executable (title update 3's, another game's, a patch module)
  }

  const uint8_t *blob = f3_tu3_patch_begin;
  const size_t blob_size = size_t(f3_tu3_patch_end - f3_tu3_patch_begin);
  PatchHeader h;
  if (blob_size < sizeof(h)) return false;
  std::memcpy(&h, blob, sizeof(h));
  if (std::memcmp(h.magic, "F3T3", 4) != 0 || h.format != 1 ||
      uint64_t(sizeof(h)) + h.header_zst_size + h.image_patch_size > blob_size) {
    REXLOG_ERROR("[f3 tu3] the built-in patch is damaged ({} bytes)", blob_size);
    return false;
  }
  const uint8_t *header_zst = blob + sizeof(h);
  const uint8_t *image_patch = header_zst + h.header_zst_size;

  std::vector<uint8_t> header(h.tu3_header_size);
  const size_t header_out = ZSTD_decompress(header.data(), header.size(), header_zst, h.header_zst_size);
  if (ZSTD_isError(header_out) || header_out != header.size()) {
    REXLOG_ERROR("[f3 tu3] title update 3's header did not decompress: {}",
                 ZSTD_isError(header_out) ? ZSTD_getErrorName(header_out) : "wrong size");
    return false;
  }

  REXLOG_INFO("[f3 tu3] default.xex is the disc's executable (version 1) with no default.xexp: converting it to "
              "title update 3's (version 301)");
  const bool converted = module->ReplaceHeaderAndImage(
      header.data(), header.size(),
      [&h, image_patch](const uint8_t *old_image, uint32_t old_size, uint8_t *new_image, uint32_t new_size) {
        if (old_size != h.disc_image_size || new_size != h.tu3_image_size) {
          REXLOG_ERROR("[f3 tu3] image sizes {:#x} -> {:#x}, the patch is for {:#x} -> {:#x}", old_size, new_size,
                       h.disc_image_size, h.tu3_image_size);
          return false;
        }
        const uint64_t old_hash = XXH3_64bits(old_image, old_size);
        if (old_hash != h.disc_image_hash) {
          REXLOG_ERROR("[f3 tu3] this version 1 image is not the one the patch is for (hash {:016X}, expected "
                       "{:016X})",
                       old_hash, h.disc_image_hash);
          return false;
        }
        ZSTD_DCtx *dctx = ZSTD_createDCtx();
        if (!dctx) return false;
        size_t r = ZSTD_DCtx_setParameter(dctx, ZSTD_d_windowLogMax, 27);
        if (!ZSTD_isError(r)) {
          r = ZSTD_DCtx_loadDictionary_advanced(dctx, old_image, old_size, ZSTD_dlm_byRef, ZSTD_dct_rawContent);
        }
        if (!ZSTD_isError(r)) {
          r = ZSTD_decompressDCtx(dctx, new_image, new_size, image_patch, h.image_patch_size);
        }
        ZSTD_freeDCtx(dctx);
        if (ZSTD_isError(r) || r != new_size) {
          REXLOG_ERROR("[f3 tu3] the image patch did not apply: {}",
                       ZSTD_isError(r) ? ZSTD_getErrorName(r) : "wrong size");
          return false;
        }
        const uint64_t new_hash = XXH3_64bits(new_image, new_size);
        if (new_hash != h.tu3_image_hash) {
          REXLOG_ERROR("[f3 tu3] the converted image has hash {:016X}, expected {:016X}", new_hash,
                       h.tu3_image_hash);
          return false;
        }
        return true;
      });
  if (converted) {
    REXLOG_INFO("[f3 tu3] converted: the image is title update 3's ({:#x} bytes, hash {:016X})", h.tu3_image_size,
                h.tu3_image_hash);
  } else {
    REXLOG_ERROR("[f3 tu3] not converted; default.xex loads as it is");
  }
  return converted;
#endif
}

}  // namespace

void Install() { rex::system::UserModule::SetXexConverter(&Convert); }

}  // namespace f3::tu3_convert
