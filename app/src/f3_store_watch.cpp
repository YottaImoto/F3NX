// f3-nx (2026-12-07): diagnostic store watch for the New Game crash.
//
// The crash: on starting a new game, the background loader thread creates the texture
// textures\effects\shinybright_e.dds (sub_822A8588 -> sub_8275B990) and calls a virtual method of the renderer
// singleton (*(0x831508D8), NiDX9Renderer, vtable 0x82007DD8), whose vtable pointer is 0 by then: "Call to invalid or
// unregistered function at guest address 0x00000000" (lr 0x8275BA84). The renderer's refcount (+4) and other fields
// are intact: one store zeroed its first word. Just before, the same thread hit ~75 tw/td traps (divide-by-zero
// checks of divw/divwu).
//
// With F3_STORE_WATCH, the generated code's card-marked stores (every store not through the stack pointer: stw/std/
// stvx/dcbz/CAS; see the block at the end of generated/renut_pch.h) also compare their address with the 20 bytes
// around the renderer's vtable word (armed by D3DDevice_Swap_hook at the first frame) and its 128-byte line, and the
// tw/td traps report where they are. Each hit logs the host return address (image+offset: the generated function by
// addr2line on build-switch/renut) and the guest backtrace.
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/system/kernel_state.h>

#include <atomic>
#include <cstdint>

extern "C" char _start;
extern "C" int RexCrashCurrentGuestBacktrace(uint32_t* out_addrs, int max_frames);

// Off until armed: an address no store reaches (lo near the top, line not 128-aligned).
extern "C" {
uint32_t g_f3_watch_lo = 0xFFFFFFF0u;
uint32_t g_f3_watch_line = 1u;
uint32_t g_f3_watch_addr = 0u;
}

namespace {

std::atomic<int> g_watch_hits{0};
std::atomic<int> g_trap_hits{0};
std::atomic<uint32_t> g_last_value{0xFFFFFFFFu};

uint32_t ReadGuest32(uint32_t va) {
  if (!va) return 0xFFFFFFFFu;
  auto* ks = rex::system::kernel_state();
  if (!ks || !ks->memory()) return 0xFFFFFFFFu;
  const uint8_t* p = ks->memory()->TranslateVirtual(va);
  if (!p) return 0xFFFFFFFFu;
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

uint64_t ImageOffset(const void* host) {
  return reinterpret_cast<uint64_t>(host) - reinterpret_cast<uint64_t>(&_start);
}

void LogGuestBacktrace(const char* what) {
  uint32_t frames[8] = {};
  const int n = RexCrashCurrentGuestBacktrace(frames, 8);
  REXLOG_WARN("[f3-watch] {} guest backtrace ({}): {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X}", what, n,
              frames[0], frames[1], frames[2], frames[3], frames[4], frames[5], frames[6], frames[7]);
}

}  // namespace

extern "C" void F3WatchArm(uint32_t renderer) {
  if (!renderer || g_f3_watch_addr == renderer) return;
  g_f3_watch_addr = renderer;
  g_f3_watch_line = renderer & ~127u;
  __atomic_store_n(&g_f3_watch_lo, renderer - 16u, __ATOMIC_RELEASE);
  g_last_value.store(ReadGuest32(renderer));
  REXLOG_WARN("[f3-watch] armed: renderer {:08X}, vtable word {:08X}; watching {:08X}..{:08X} and line {:08X}",
              renderer, g_last_value.load(), renderer - 16u, renderer + 3u, g_f3_watch_line);
}

extern "C" __attribute__((noinline)) void F3WatchHit(uint32_t ea) {
  const void* ra = __builtin_return_address(0);
  const uint32_t now = ReadGuest32(g_f3_watch_addr);
  const uint32_t before = g_last_value.exchange(now);
  const bool zeroed = now == 0 && before != 0;
  const int n = g_watch_hits.fetch_add(1);
  if (n < 400 || zeroed) {
    REXLOG_WARN("[f3-watch] store at {:08X} (renderer {:08X}): vtable word {:08X} -> {:08X}{} | host image+{:#x}",
                ea, g_f3_watch_addr, before, now, zeroed ? " ZEROED" : "", ImageOffset(ra));
    if (n < 64 || zeroed) LogGuestBacktrace(zeroed ? "ZEROED" : "store");
  }
}

extern "C" __attribute__((noinline)) void F3TrapHit(uint32_t lr, uint32_t type) {
  const void* ra = __builtin_return_address(0);
  const int n = g_trap_hits.fetch_add(1);
  if (n < 600) {
    REXLOG_WARN("[f3-watch] tw/td trap (type {}) lr {:08X} host image+{:#x} | renderer vtable word {:08X}", type, lr,
                ImageOffset(ra), ReadGuest32(g_f3_watch_addr));
    if (n < 40) LogGuestBacktrace("trap");
  }
}
