#!/usr/bin/env bash
# Build PGO-generate or PGO-use+LTO Switch NRO for Fallout 3 (f3-nx).
# Usage:
#   bash tools/f3_build_switch_pgo.sh generate             -> out/f3nx_pgo_capture.nro (non-LTO instrumented)
#   bash tools/f3_build_switch_pgo.sh merge <streams_dir>  -> merges banjo_pgo_*.stream into pgo-inplace/*.gcda
#   bash tools/f3_build_switch_pgo.sh use                  -> out/f3nx.nro (PGO + LTO optimized)
set -euo pipefail

MODE="${1:-generate}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_HOST="${F3_TOOLS_DIR:-$HOME/tools}"
UID_GID="$(id -u):$(id -g)"

if [ "$MODE" = "merge" ]; then
  STREAMS_DIR="${2:-}"
  if [ -z "$STREAMS_DIR" ] || [ ! -d "$STREAMS_DIR" ]; then
    echo "Usage: $0 merge <folder_with_banjo_pgo_stream_files>" >&2
    exit 1
  fi
  STREAMS_ABS="$(cd "$STREAMS_DIR" && pwd)"
  shopt -s nullglob
  STREAMS=("$STREAMS_ABS"/banjo_pgo_*.stream)
  shopt -u nullglob
  if [ "${#STREAMS[@]}" -eq 0 ]; then
    echo "No banjo_pgo_*.stream files found in $STREAMS_ABS" >&2
    exit 1
  fi
  rm -rf "$ROOT/pgo-inplace"
  mkdir -p "$ROOT/pgo-inplace"
  for s in "${STREAMS[@]}"; do
    base="$(basename "$s")"
    echo "Merging $base..."
    docker run --rm --user "$UID_GID" \
      -v "$ROOT:/work" \
      -v "$STREAMS_ABS:/streams:ro" \
      -w /work \
      devkitpro/devkita64:latest \
      /opt/devkitpro/devkitA64/bin/aarch64-none-elf-gcov-tool merge-stream "/streams/$base"
  done
  python3 "$ROOT/tools/pgo_summary.py" "$ROOT/pgo-inplace" "${#STREAMS[@]}"
  exit 0
elif [ "$MODE" = "generate" ]; then
  BUILD_HOST="$HOME/f3nx/build-switch-pgo-gen"
  OUT_NRO="/work/out/f3nx_pgo_capture.nro"
  EXTRA_FLAGS=(-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=OFF)
elif [ "$MODE" = "use" ]; then
  BUILD_HOST="$HOME/f3nx/build-switch-pgo-use"
  OUT_NRO="/work/out/f3nx.nro"
  EXTRA_FLAGS=(-DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON -DBANJO_SWITCH_LTO_JOBS=6)
else
  echo "Usage: $0 [generate|merge <streams_dir>|use]" >&2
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
