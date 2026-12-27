#!/usr/bin/env bash
# f3-nx: a fast test build (no LTO) in its own build folder, for console A/B runs. The release build stays
# tools/f3_build_switch.sh (LTO, ~/f3nx/build-switch-lto): switching flags here recompiles nothing there.
# Without LTO the link takes about a minute instead of 10-15 and a change rebuilds only its files; the game runs a few
# percent slower than the release, which does not matter for a behaviour test. The NRO is out/f3nx_test.nro.
#
# Flags: the release's, except the ones under test (below). Extra CMake options can be passed as arguments:
#   bash tools/f3_build_switch_test.sh -DBLUR_NEAR_EXACT=OFF
# F3_TEST_JOBS (default 7): parallel compiles; full code generation of the game's files takes 1-2 GB each, and WSL
# has 12 GB (+8 GB swap).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_HOST="$HOME/f3nx/build-switch-test"
TOOLS_HOST="${F3_TOOLS_DIR:-$HOME/tools}"
UID_GID="$(id -u):$(id -g)"
JOBS="${F3_TEST_JOBS:-7}"
mkdir -p "$BUILD_HOST" "$ROOT/out"

if [ -f "$BUILD_HOST/build.ninja" ] && [ ! -w "$BUILD_HOST/build.ninja" ]; then
  docker run --rm -v "$BUILD_HOST:/build" devkitpro/devkita64:latest chown -R "$UID_GID" /build
fi

CMAKE_COMMON=(
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_TOOLCHAIN_FILE=/work/tools/switch/cmake/switch-devkitA64.cmake
  -DREXSDK_DIR=/work/sdk
  -DREXGLUE_SWITCH_NVK=OFF
  -DBANJO_DEKO3D_SPIRV_CROSS=/tools/spirv-cross-build/spirv-cross
  -DBANJO_DEKO3D_UAM=/tools/uam-f3-build/uam
  -DRENUT_TOML_CHECK=OFF
  -DBANJO_SWITCH_LTO=OFF
  -DBANJO_SWITCH_SDK_OPT=ON
  -DBANJO_SWITCH_SDK_OBJECT_OPT=ON
  -DSSASR_NO_AB=ON
  -DREX_THREADING_HORIZON_WAITS=ON
  -DBANJO_GENERATED_NO_TRAPPING_MATH=ON
  -DBLUR_NEAR_EXACT=ON
  -DSSASR_NO_THREADSAFE_STATICS_MORE=ON
  # Under test (the physics: items flying after a hit, bodies stretched after death): the 204 machine copies of hot
  # game functions hooked, each with its key, instead of compiled in place (banjo_cpu_native_bulk = false turns them
  # all off; banjo_cpu_native_sub_<address> one at a time).
  -DSASRT_HOT_IN_PLACE=OFF
  "$@"
)

# 1. Configure
docker run --rm --user "$UID_GID" -v "$ROOT:/work" -v "$BUILD_HOST:/build" -v "$TOOLS_HOST:/tools:ro" -w /work \
  devkitpro/devkita64:latest cmake -S /work/app -B /build -G Ninja "${CMAKE_COMMON[@]}"

# 2. Pre-generated host shaders (as tools/f3_build_switch.sh)
if grep -qE 'glslangValidator|dxc-linux|deko3d_host_shader\.py' "$BUILD_HOST/build.ninja"; then
  python3 "$ROOT/tools/f3_pregen_host_shaders.py" "$BUILD_HOST"
  python3 - "$BUILD_HOST/build.ninja" <<'PY'
import sys
p = sys.argv[1]
lines = open(p, encoding='utf-8').read().splitlines()
out, n = [], 0
for line in lines:
    if line.startswith('  COMMAND = ') and any(k in line for k in ('glslangValidator', 'dxc-linux', 'deko3d_host_shader.py')):
        out.append('  COMMAND = true')
        n += 1
    else:
        out.append(line)
open(p, 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print(f'Patched {n} pre-generated host shader rules in build.ninja')
PY
fi

# 3. Build
docker run --rm --user "$UID_GID" -v "$ROOT:/work" -v "$BUILD_HOST:/build" -v "$TOOLS_HOST:/tools:ro" -w /work \
  -e JOBS="$JOBS" devkitpro/devkita64:latest bash -c '
    set -euo pipefail
    cmake --build /build -j"$JOBS"
    cp -v /build/renut.nro /work/out/f3nx_test.nro
    ls -lh /work/out/f3nx_test.nro
  '
