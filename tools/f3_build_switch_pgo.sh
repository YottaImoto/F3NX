#!/usr/bin/env bash
# Build PGO-generate or PGO-use+LTO Switch NRO for Fallout 3 (f3-nx).
# Usage:
#   bash tools/f3_build_switch_pgo.sh generate   -> out/f3nx_pgo_capture.nro (non-LTO instrumented)
#   bash tools/f3_build_switch_pgo.sh use        -> out/f3nx.nro (PGO + LTO optimized)
set -euo pipefail

MODE="${1:-generate}"
ROOT="/mnt/d/CODE/F3NX/f3-nx"
TOOLS_HOST="$HOME/tools"
UID_GID="$(id -u):$(id -g)"

if [ "$MODE" = "generate" ]; then
  BUILD_HOST="$HOME/f3nx/build-switch-pgo-gen"
  OUT_NRO="/work/out/f3nx_pgo_capture.nro"
  EXTRA_FLAGS=(-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=OFF)
elif [ "$MODE" = "use" ]; then
  BUILD_HOST="$HOME/f3nx/build-switch-pgo-use"
  OUT_NRO="/work/out/f3nx.nro"
  EXTRA_FLAGS=(-DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON -DBANJO_SWITCH_LTO_JOBS=6)
else
  echo "Usage: $0 [generate|use]" >&2
  exit 1
fi

mkdir -p "$BUILD_HOST" "$ROOT/out"

CMAKE_COMMON=(
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_TOOLCHAIN_FILE=/work/tools/switch/cmake/switch-devkitA64.cmake
  -DREXSDK_DIR=/work/sdk
  -DREXGLUE_SWITCH_NVK=OFF
  -DBANJO_DEKO3D_SPIRV_CROSS=/tools/spirv-cross-build/spirv-cross
  -DBANJO_DEKO3D_UAM=/tools/uam-f3-build/uam
  -DRENUT_TOML_CHECK=OFF
  -DSASRT_HOT_IN_PLACE=ON
  -DBANJO_SWITCH_SDK_OPT=ON
  -DBANJO_SWITCH_SDK_OBJECT_OPT=ON
  -DSSASR_NO_AB=ON
  -DREX_THREADING_HORIZON_WAITS=ON
  -DBANJO_GENERATED_NO_TRAPPING_MATH=ON
  -DBLUR_NEAR_EXACT=ON
  -DSSASR_NO_THREADSAFE_STATICS_MORE=ON
  "${EXTRA_FLAGS[@]}"
)

docker run --rm \
  --user "$UID_GID" \
  -v "$ROOT:/work" \
  -v "$BUILD_HOST:/build" \
  -v "$TOOLS_HOST:/tools:ro" \
  -w /work \
  devkitpro/devkita64:latest \
  cmake -S /work/app -B /build -G Ninja "${CMAKE_COMMON[@]}"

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

docker run --rm \
  --user "$UID_GID" \
  -v "$ROOT:/work" \
  -v "$BUILD_HOST:/build" \
  -v "$TOOLS_HOST:/tools:ro" \
  -w /work \
  devkitpro/devkita64:latest \
  bash -c "
    set -euo pipefail
    cmake --build /build -j${F3_JOBS:-7}
    cp -v /build/renut.nro $OUT_NRO
    ls -lh $OUT_NRO
  "
