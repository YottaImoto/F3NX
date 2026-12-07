// gears-nx (2026-11-28): a port's look at the files the game opens. NtCreateFile (xboxkrnl_io.cpp) calls the hook on
// the opening thread with the guest's path (e.g. "D:\WarGame\Movies\EpicLogo.bik") before it opens the file, so a
// port can hold that thread there: Gears of War's disclaimer waits for A before the first movie is opened.
#pragma once

#include <cstdint>
#include <string_view>

namespace rex::kernel::xboxkrnl {

using BeforeOpenHook = void (*)(std::string_view path);
// One hook; null for none (the default).
void SetBeforeOpenHook(BeforeOpenHook hook);

// Port 549 (fnxf_xiii-2, 2026-11-10): called on the reading thread before each synchronous NtReadFile writes guest
// memory, with the buffer and its length (render/draw.cpp: the memexports pending over it written first). One hook;
// null for none (the default).
using BeforeReadHook = void (*)(uint32_t guest_buffer, uint32_t bytes);
void SetBeforeReadHook(BeforeReadHook hook);

}  // namespace rex::kernel::xboxkrnl
