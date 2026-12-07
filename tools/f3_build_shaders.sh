#!/usr/bin/env bash
set -euo pipefail

ROOT="/mnt/d/CODE/F3NX/f3-nx"
WORK="$HOME/f3nx/out"
OUT_SWITCH="$ROOT/app/out/renut_switch"
DOCKER_MOUNT="/work"

mkdir -p "$OUT_SWITCH"

echo "=== [1/4] SPIR-V -> uam GLSL + uam check (614 shaders) ==="
python3 - <<'PY'
import sys, os
sys.path.insert(0, '/mnt/d/CODE/F3NX/f3-nx/tools')
import deko3d_shaders
deko3d_shaders.SPIRV_CROSS = os.path.expanduser('~/tools/spirv-cross-build/spirv-cross')
deko3d_shaders.UAM = os.path.expanduser('~/tools/uam')
sys.argv = [
    'deko3d_shaders.py',
    '--spirv', os.path.expanduser('~/f3nx/out/deko3d_shaders/spirv'),
    '--out', os.path.expanduser('~/f3nx/out/deko3d_shaders'),
    '--uam-timeout', '30',
]
deko3d_shaders.main()
PY
cat "$WORK/deko3d_shaders/report.txt"

echo "=== [2/4] GLSL optimization pass (deko3d_glsl_opt.py) ==="
python3 "$ROOT/tools/deko3d_glsl_opt.py" \
    --in "$WORK/deko3d_shaders/glsl" \
    --out "$WORK/deko3d_shaders/glsl_opt"

echo "=== [3/4] Package GLSL for Switch (deko3d_shader_package.py --raw) ==="
python3 "$ROOT/tools/deko3d_shader_package.py" \
    --glsl "$WORK/deko3d_shaders/glsl_opt" \
    --out "$WORK/renut_switch" \
    --raw

echo "=== [4/4] Generate shader_cache_switch.cpp + spirv_cache.zst ==="
python3 "$ROOT/tools/renut_switch_shader_cache.py" \
    --pc "$WORK/pc-me"

# Copy GLSL package into app/out/renut_switch and fix .incbin paths for Docker (/work/...)
cp -v "$WORK/renut_switch/deko3d_glsl.bin" "$OUT_SWITCH/deko3d_glsl.bin"
cp -v "$WORK/renut_switch/deko3d_glsl_switch.cpp" "$OUT_SWITCH/deko3d_glsl_switch.cpp"

python3 - <<'PY'
import re, os
out_switch = '/mnt/d/CODE/F3NX/f3-nx/app/out/renut_switch'
for fname, target in [
    ('shader_cache_switch.cpp', '/work/app/out/renut_switch/spirv_cache.zst'),
    ('deko3d_glsl_switch.cpp', '/work/app/out/renut_switch/deko3d_glsl.bin'),
]:
    p = os.path.join(out_switch, fname)
    txt = open(p, encoding='utf-8').read()
    new_txt = re.sub(r'\.incbin \\"[^"]+\\"', f'.incbin \\"{target}\\"', txt)
    assert target in new_txt, f'Failed to rewrite .incbin in {fname}'
    open(p, 'w', encoding='utf-8').write(new_txt)
    print(f'Patched .incbin in {fname} -> {target}')
PY

ls -lh "$OUT_SWITCH"
