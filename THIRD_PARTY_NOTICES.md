# Third-party notices

F3NX is built on the work of other projects. Their licenses apply to their code and to the parts of this repository
derived from it. The code written for this port is under the license of the folder it is in (see below).

## Projects this port is derived from

| Project | Used for | License |
|---|---|---|
| [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) by ChanseyIsTheBest (with the fixes of the ports listed in [docs/renut-base-README.md](docs/renut-base-README.md)) | The starting point of this repository: `app/` (application, Renut renderer on deko3d, CPU passes), `tools/`, `docs/`, the Switch build of the SDK | GPL-3.0 (`LICENSE`) |
| [reNut](https://github.com/masterspike52/reNut) by masterspike52 and contributors | The Direct3D-level renderer in `app/src/renut_engine` (reused in the base with its author's permission) | see the base's credits |
| [FNV-NX](https://github.com/CypherNoodle/FNV-NX) by CypherNoodle | Fixes for the same Gamebryo engine ported to Fallout 3 (marked "from FNV-NX" in the code: face and hair depth hand-over, texture and UI scale fixes, memory progress snapshot) | GPL-3.0 |
| [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) by Tom Clay, with portions from [Xenia](https://xenia.jp) (Ben Vanik and the Xenia contributors) | `sdk/`: code generator, Xbox 360 kernel and runtime, XMA audio, virtual file system | BSD-3-Clause (`sdk/LICENSE`) |
| Horizon (Switch) layer of the SDK by [StevensND](https://github.com/StevensND) ([nfsmw-nx](https://github.com/StevensND/nfsmw-nx)) and the ports after it | `sdk/src/**/*_switch.*`, `sdk/src/ui/switch_*.cpp`, `sdk/switch_compat/`, `sdk/cmake/rexglue_switch.cmake` | BSD-3-Clause (as part of the SDK) |
| [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) by hedge-dev and contributors | `app/thirdparty/reblue-XenosRecomp`: the Xenos shader translator; `shaders/`: older shader tools | MIT (`shaders/LICENSE.md` and the files in the folder) |
| [plume](https://github.com/renderbag/plume) (from UnleashedRecomp) | `app/thirdparty/plume`: the render interface, with its deko3d backend | MIT |
| [deko3d](https://github.com/devkitPro/deko3d) and [uam](https://github.com/devkitPro/uam) by fincs | The Switch GPU API and shader compiler (`app/thirdparty/uam`, with SwitchWakerHD's patches) | zlib / GPL-2.0-or-later (uam, a build tool only) |

The SDK (`sdk/`) keeps its BSD-3-Clause license, `shaders/` and the third-party folders keep theirs. The rest of this
repository (`app/`, `tools/`, `docs/`) is GPL-3.0 (`LICENSE`).

## Libraries

Kept in `sdk/thirdparty` and `app/thirdparty`, each with its own license file:

| Library | License |
|---|---|
| [FFmpeg](https://ffmpeg.org) (libavcodec, libavutil: the XMA audio decoder) | LGPL-2.1-or-later (configured without GPL parts) |
| [libmspack](https://www.cabextract.org.uk/libmspack/) (LZX decompression) | LGPL-2.1 |
| [glslang](https://github.com/KhronosGroup/glslang), [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools), [SPIRV-Headers](https://github.com/KhronosGroup/SPIRV-Headers), [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers), [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) | BSD-3-Clause, Apache-2.0, MIT (see each) |
| [fmt](https://github.com/fmtlib/fmt), [spdlog](https://github.com/gabime/spdlog), [Dear ImGui](https://github.com/ocornut/imgui), [SIMDe](https://github.com/simd-everywhere/simde), [toml++](https://github.com/marzer/tomlplusplus), [o1heap](https://github.com/pavel-kirienko/o1heap), [SMAA](https://github.com/iryoku/smaa) | MIT |
| [xxHash](https://github.com/Cyan4973/xxHash) | BSD-2-Clause |
| [LZ4](https://github.com/lz4/lz4) | BSD-2-Clause |
| [utfcpp](https://github.com/nemtrif/utfcpp) | BSL-1.0 |
| [CLI11](https://github.com/CLIUtils/CLI11) | BSD-3-Clause |
| aes_128, tiny-AES-c, disruptorplus, the RenderDoc API header, the PowerPC disassembler, zxc | see the license file of each in `sdk/thirdparty` |
| [libnx](https://github.com/switchbrew/libnx) and the devkitA64 runtime (newlib, libstdc++) | ISC; newlib and GCC runtime licenses |

Only for builds on a computer, never in the Switch NRO: SDL3 (zlib), MoltenVK and the Vulkan loader (Apache-2.0),
Tracy (BSD-3-Clause), Catch2 (BSL-1.0), DirectXShaderCompiler (University of Illinois/NCSA).

## Trademarks

"Fallout" and "Fallout 3" are trademarks of Bethesda Softworks LLC, a ZeniMax Media company. Xbox 360 is a trademark of
Microsoft. Nintendo Switch is a trademark of Nintendo. This project is not affiliated with or endorsed by any of them.
