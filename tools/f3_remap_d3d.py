#!/usr/bin/env python3
"""f3-nx: Remaps Renut's D3DDevice offsets, guest data globals, and D3D9 hook table
from renut_ultimate_base (Katamari, XDK 2.0.5632) to Fallout 3 (XDK 2.0.7645.0).

Fallout 3's XDK 2.0.7645.0 CDevice layout matches Banjo N&B pre-TU3:
  0x0000..0x2ABF (0..10943):     N&B TU3 + 0
  0x2AC0..0x2E33 (10944..11827): N&B TU3 - 4
  0x2E34..0x338F (11828..13199): N&B TU3 - 8
  0x3390..0x5E7F (13200..24191): N&B TU3 + 0
  kDeviceAllocSize = 0x5E00
"""
import argparse
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GPU = os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu')
HOOKS = os.path.join(GPU, 'd3d', 'hooks')
IMG_PATH = os.path.join(ROOT, 'out', 'renut_image.bin')

# Katamari -> Fallout 3 guest data addresses
DATA_KAT_TO_F3 = {
    0x82AD93F8: 0x83015E78,  # kGlobalQwordVa
    0x82000750: 0x820006F8,  # kVdGlobalDeviceImportSlot
    0x820FC1F8: 0x8207CDA0,  # kDeviceCapsVa
    0x820FAEB4: 0x8200084C,  # kFullViewport
    0x8315DFE0: 0x8323B16C,  # kGameNoLargePagesVa
    0x820FA9D0: 0x82001CF8,  # kFormatTable
    0x8315E830: 0x8314AE90,  # kHiZOwnerVa
    0x82AD8E48: 0x830158C8,  # kRenderStateTable
    0x82AD9308: 0x83015D88,  # kSamplerStateTable
}

F3_ZONES = [
    (0, 10943, 0),
    (10944, 11827, -4),
    (11828, 13199, -8),
    (13200, 24191, 0),
]

def f3_from_nb(nb_val):
    if nb_val == 0x5E00:
        return 0x5E00
    for lo, hi, d in F3_ZONES:
        if lo <= nb_val <= hi:
            return nb_val + d
    return nb_val

# Verified Fallout 3 hooks by (filename, hook_handler_name, occurrence_index)
# occurrence_index is 0-based for handlers that appear twice (e.g. Get2DSurfaceDesc, SetRenderTarget).
HOOK_MAP = {
    # device.cpp
    ('device.cpp', 'Direct3D_CreateDevice_hook', 0): 'sub_82732858',
    ('device.cpp', 'D3DDevice_AddRef_hook', 0): 'sub_8220A6C8',
    ('device.cpp', 'D3DDevice_Release_hook', 0): 'sub_8220B168',
    ('device.cpp', 'D3DDevice_AcquireThreadOwnership_hook', 0): 'sub_827323F0',
    ('device.cpp', 'D3DDevice_ReleaseThreadOwnership_hook', 0): 'sub_8220B160',
    ('device.cpp', 'D3DDevice_GetDeviceCaps_hook', 0): 'sub_8273EC78',
    ('device.cpp', 'D3DDevice_GetDisplayMode_hook', 0): 'sub_8273EC90',
    ('device.cpp', 'D3DDevice_BlockOnFence_hook', 0): 'sub_822600E0',
    ('device.cpp', 'BlockOnFence_hook', 0): 'sub_82260140',
    ('device.cpp', 'CBlocker_Check_hook', 0): 'sub_8222E818',
    ('device.cpp', 'D3D_SynchronizeToPresentationInterval_hook', 0): 'sub_8220C8A0',
    ('device.cpp', 'D3DResource_GetDevice_hook', 0): 'sub_8273D620',
    ('device.cpp', 'D3DDevice_SetGammaRamp_flags_hook', 0): 'sub_8273CB28',
    ('device.cpp', 'D3DDevice_SetPWLGamma_flags_hook', 0): 'sub_8273CBF8',
    ('device.cpp', 'D3D_XenonGpu_Initialize_hook', 0): 'sub_82740B80',
    ('device.cpp', 'D3D_InitializeApiState_hook', 0): 'sub_82740518',
    ('device.cpp', 'D3D_InitializePresentationParameters_hook', 0): 'sub_82740780',
    ('device.cpp', 'D3D_CDevice_Uninitialize_hook', 0): 'sub_82740F78',
    ('device.cpp', 'KickOff_hook', 0): 'sub_82247730',
    ('device.cpp', 'KickOffSegment_hook', 0): 'sub_82220640',
    ('device.cpp', 'BeginRingBig_hook', 0): 'sub_82247830',
    ('device.cpp', 'RingBufferDeviceAllocate_hook', 0): 'sub_82218F40',
    ('device.cpp', 'D3DDevice_SetRingBufferParameters_hook', 0): 'sub_8273E670',
    ('device.cpp', 'D3DDevice_Swap_hook', 0): 'sub_82210AF0',
    ('device.cpp', 'IsFencePending_hook', 0): 'sub_8273E478',
    ('device.cpp', 'D3DDevice_InsertCallback_hook', 0): 'sub_8273E590',

    # draw.cpp
    ('draw.cpp', 'D3DDevice_DrawVertices_hook', 0): 'sub_82C1CBC0',
    ('draw.cpp', 'D3DDevice_DrawIndexedVertices_hook', 0): 'sub_82233870',
    ('draw.cpp', 'D3DDevice_DrawVerticesUP_hook', 0): 'sub_82C1CB78',
    ('draw.cpp', 'D3DDevice_DrawIndexedVerticesUP_hook', 0): 'sub_8221F5F8',
    ('draw.cpp', 'D3DDevice_BeginVertices_hook', 0): 'sub_82C1C6D0',
    ('draw.cpp', 'D3DDevice_ClearF_hook', 0): 'sub_8221CE60',
    ('draw.cpp', 'D3DDevice_Clear_hook', 0): 'sub_8221CF88',
    ('draw.cpp', 'D3DDevice_Resolve_hook', 0): 'sub_8222CC68',
    ('draw.cpp', 'D3DDevice_SetVertexShader_hook', 0): 'sub_822412D0',
    ('draw.cpp', 'D3DDevice_SetPixelShader_hook', 0): 'sub_8222DAD0',

    # resource.cpp
    ('resource.cpp', 'D3DDevice_CreateSurface_hook', 0): 'sub_8273AE68',
    ('resource.cpp', 'D3DDevice_CreateTexture_hook', 0): 'sub_8273AD48',
    ('resource.cpp', 'D3DDevice_CreateVertexBuffer_hook', 0): 'sub_8273D688',
    ('resource.cpp', 'D3DDevice_CreateIndexBuffer_hook', 0): 'sub_8273D7B0',
    ('resource.cpp', 'D3DResource_Destroy_hook', 0): 'sub_8273CDE8',
    ('resource.cpp', 'LockResource_hook', 0): 'sub_8273CFF8',
    ('resource.cpp', 'D3D_UnlockResource_hook', 0): 'sub_8273D300',
    ('resource.cpp', 'D3DVertexBuffer_Lock_hook', 0): 'sub_8273D750',
    ('resource.cpp', 'D3DVertexBuffer_Unlock_hook', 0): 'sub_8273D7A0',
    ('resource.cpp', 'D3DIndexBuffer_Lock_hook', 0): 'sub_8273D860',
    ('resource.cpp', 'D3DConstantBuffer_Unlock_hook', 0): 'sub_8273D8A8',
    ('resource.cpp', 'D3D_LockSurface_hook', 0): 'sub_8273A128',
    ('resource.cpp', 'D3D_Lock2DSurface_hook', 0): 'sub_8273A200',
    ('resource.cpp', 'D3D_Lock3DSurface_hook', 0): 'sub_8273A290',
    ('resource.cpp', 'D3DLineTexture_LockRect_hook', 0): 'sub_8273ABB0',
    ('resource.cpp', 'D3DSurface_LockRect_hook', 0): 'sub_8273B038',
    ('resource.cpp', 'D3DVolume_LockBox_hook', 0): 'sub_8273B0A8',
    ('resource.cpp', 'D3DArrayTexture_UnlockRect_hook', 0): 'sub_82738EF0',
    ('resource.cpp', 'D3DSurface_UnlockRect_hook', 0): 'sub_82738F08',
    ('resource.cpp', 'D3DResource_AddRef_hook', 0): 'sub_8273D528',
    ('resource.cpp', 'D3DResource_Release_hook', 0): 'sub_8273D5A0',
    ('resource.cpp', 'D3DSurface_GetDesc_hook', 0): 'sub_8273AFA0',
    ('resource.cpp', 'D3DVolume_GetDesc_hook', 0): 'sub_8273B060',
    ('resource.cpp', 'Get2DSurfaceDesc', 0): 'sub_82739A60',
    ('resource.cpp', 'Get2DSurfaceDesc', 1): 'sub_8273AC88',
    ('resource.cpp', 'Get3DSurfaceDesc', 0): 'sub_82739B60',
    ('resource.cpp', 'Get3DSurfaceDesc', 1): 'sub_8273AC90',
    ('resource.cpp', 'LevelLayout_hook', 0): 'sub_82739698',
    ('resource.cpp', 'SubresourceLayout_hook', 0): 'sub_82739C60',
    ('resource.cpp', 'D3DBaseTexture_GetLevelCount_hook', 0): 'sub_8273A8D0',
    ('resource.cpp', 'D3DTexture_GetSurfaceLevel_hook', 0): 'sub_8273AAF8',
    ('resource.cpp', 'D3DCubeTexture_GetCubeMapSurface_hook', 0): 'sub_8273ABD0',
    ('resource.cpp', 'D3DVolumeTexture_GetVolumeLevel_hook', 0): 'sub_8273AC98',
    ('resource.cpp', 'SetTextureHeader_hook', 0): 'sub_8273A340',
    ('resource.cpp', 'FindTextureSize_hook', 0): 'sub_827391D0',
    ('resource.cpp', 'GetMaxMipLevels_hook', 0): 'sub_82739028',
    ('resource.cpp', 'GetTextureDimensions_hook', 0): 'sub_82738DB8',
    ('resource.cpp', 'GetGpuTextureDimensions_hook', 0): 'sub_82738E50',
    ('resource.cpp', 'BlockSizeOfGpuFormat_hook', 0): 'sub_82738F90',  # 2026-12-07: was 0x82738F20 (EDRAM helper)
    ('resource.cpp', 'AlignTextureDimensions_hook', 0): 'sub_827390B0',  # 2026-12-07: was 0x82738F90
    ('resource.cpp', 'GetMipTailLevelOffsetCoords_hook', 0): 'sub_82739540',  # 2026-12-07: was 0x827390B0

    # shader.cpp
    ('shader.cpp', 'D3DDevice_CreateVertexShader_hook', 0): 'sub_827359E8',
    ('shader.cpp', 'D3DDevice_CreatePixelShader_hook', 0): 'sub_827358D8',
    ('shader.cpp', 'D3DDevice_CreateVertexDeclaration_hook', 0): 'sub_82734588',
    ('shader.cpp', 'XGRegisterVertexShader_hook', 0): 'sub_827343A0',

    # state.cpp
    ('state.cpp', 'D3DDevice_SetTexture_hook', 0): 'sub_82232E98',
    ('state.cpp', 'D3DDevice_SetStreamSource_hook', 0): 'sub_82234AE8',
    ('state.cpp', 'D3DDevice_SetIndices_hook', 0): 'sub_82234E40',
    ('state.cpp', 'D3DDevice_SetVertexDeclaration_hook', 0): 'sub_822261D8',
    ('state.cpp', 'D3DDevice_SetViewport_hook', 0): 'sub_822270A8',
    ('state.cpp', 'D3D_SetViewport_hook', 0): 'sub_82226E50',
    ('state.cpp', 'D3DDevice_SetScissorRect_hook', 0): 'sub_82226D58',
    ('state.cpp', 'D3D_SetSurfaceClip_hook', 0): 'sub_82226A68',
    ('state.cpp', 'D3DDevice_SetRenderTarget_hook', 0): 'sub_822457C8',
    ('state.cpp', 'D3DDevice_SetRenderTarget_hook', 1): 'sub_82247728',
    ('state.cpp', 'D3DDevice_SetDepthStencilSurface_hook', 0): 'sub_822473B8',
    ('state.cpp', 'D3D_SetSurfaceInfo_hook', 0): 'sub_82245B10',
    ('state.cpp', 'D3DDevice_SetPredication_hook', 0): 'sub_82210598',
    ('state.cpp', 'D3D_CleanupGprAllocationSetup_hook', 0): 'sub_827341D0',
    ('state.cpp', 'D3DDevice_UnsetAll_hook', 0): 'sub_827326A0',
    ('state.cpp', 'D3D_ResetAllState_hook', 0): 'sub_82740EA8',
    ('state.cpp', 'D3DDevice_BlockUntilIdle_hook', 0): 'sub_8273E5F8',
    ('state.cpp', 'D3DDevice_SetVertexShaderConstantB_hook', 0): 'sub_827341E0',
    ('state.cpp', 'D3DDevice_SetPixelShaderConstantB_hook', 0): 'sub_82734240',
    ('state.cpp', 'D3DDevice_SetVertexShaderConstantI_hook', 0): 'sub_827342A0',
    ('state.cpp', 'D3DDevice_SetPixelShaderConstantI_hook', 0): 'sub_827342F8',
    ('state.cpp', 'D3DDevice_EndIndexedVertices_hook', 0): 'sub_82C1CB68',
}

RAW_MAP = {
    ('draw.cpp', 'sub_824EFBC8'): 'sub_82251AF8',  # D3DDevice_BeginTiling
    ('draw.cpp', 'sub_824F0150'): 'sub_82215060',  # D3DDevice_EndTiling
}

def load_state_tables():
    with open(IMG_PATH, 'rb') as f:
        img = f.read()
    def u32(va):
        off = va - 0x82000000
        return struct.unpack('>I', img[off:off+4])[0]
    rs = {}
    for i in range(101):
        g, s, _ = u32(0x830158C8 + i*12), u32(0x830158C8 + i*12 + 4), u32(0x830158C8 + i*12 + 8)
        rs[('GetRenderStateHook', i)] = f'sub_{g:08X}'
        rs[('SetRenderStateHook', i)] = f'sub_{s:08X}'
    ss = {}
    for i in range(20):
        g, s, _ = u32(0x83015D88 + i*12), u32(0x83015D88 + i*12 + 4), u32(0x83015D88 + i*12 + 8)
        ss[('GetSamplerStateHook', i)] = f'sub_{g:08X}'
        ss[('SetSamplerStateHook', i)] = f'sub_{s:08X}'
    return rs, ss

def remap_offsets(dry_run=False):
    """Rewrite all Katamari offsets & guest data globals in app/src/renut_engine/gpu/ to Fallout 3."""
    pair_re = re.compile(r'(0x[0-9A-Fa-f]+|\d+)->(0x[0-9A-Fa-f]+|\d+)')
    num_tok = lambda s: re.compile(r'(?<![0-9A-Za-z_.])' + re.escape(s) + r'(?![0-9A-Za-z_.])')
    total_lines = 0
    for dirpath, _, files in os.walk(GPU):
        for fn in sorted(files):
            if not fn.endswith(('.h', '.cpp')):
                continue
            path = os.path.join(dirpath, fn)
            rel = os.path.relpath(path, GPU).replace('\\', '/')
            raw = open(path, encoding='utf-8', newline='').read()
            nl = '\r\n' if '\r\n' in raw else '\n'
            lines = raw.split(nl)
            changed = False
            for i, line in enumerate(lines):
                if 'f3-nx:' in line:
                    continue
                cut = line.find('//')
                head, tail = (line, '') if cut < 0 else (line[:cut], line[cut:])
                new_head = head
                edits = []

                # 1. Guest data addresses (Katamari -> F3)
                for kat_va, f3_va in DATA_KAT_TO_F3.items():
                    for s in (f'0x{kat_va:08X}', f'0x{kat_va:08x}'):
                        if s in new_head:
                            new_head = new_head.replace(s, f'0x{f3_va:08X}')
                            edits.append(f'{s}->0x{f3_va:08X}')

                # 2. Offset literals previously rewritten by katamari-nx (comment has 'OLD->NEW')
                if 'katamari-nx:' in tail and '->' in tail:
                    kat_part = tail[tail.index('katamari-nx:'):]
                    for old_s, kat_s in pair_re.findall(kat_part):
                        hexa = old_s.lower().startswith('0x')
                        nb_v = int(old_s, 16) if hexa else int(old_s)
                        kat_v = int(kat_s, 16) if kat_s.lower().startswith('0x') else int(kat_s)
                        if nb_v >= 0x82000000:
                            continue  # handled by DATA_KAT_TO_F3 above
                        f3_v = f3_from_nb(nb_v)
                        if f3_v == kat_v:
                            continue
                        f3_s = f'0x{f3_v:X}' if hexa else str(f3_v)
                        # Match kat_s (case-insensitive hex) in code part
                        pat = re.compile(r'(?<![0-9A-Za-z_.])' + re.escape(kat_s) + r'(?![0-9A-Za-z_.])', re.I)
                        if pat.search(new_head):
                            new_head = pat.sub(f3_s, new_head)
                            edits.append(f'{kat_s}->{f3_s}')

                if new_head != head:
                    lines[i] = new_head + tail + f'  // f3-nx: {", ".join(edits)}'
                    changed = True
                    total_lines += 1
            if changed and not dry_run:
                open(path, 'w', encoding='utf-8', newline='').write(nl.join(lines))
    print(f'[offsets] Rewrote {total_lines} lines across app/src/renut_engine/gpu/')

def remap_hooks(dry_run=False):
    rs_map, ss_map = load_state_tables()
    hook_re = re.compile(
        r'^(\s*)BANJO_RENUT_(UNHOOKED_)?(HOOK|HOOK_SHARED|HOOK_RAW|HOOK_RAW_SHARED)\((sub_[0-9A-Fa-f]{8})(,\s*([^)]+))?\)(.*)$'
    )
    rs_ss_re = re.compile(r'^(Set|Get)(Render|Sampler)StateHook<(\d+)>$')
    used = {}
    stats = {'mapped': 0, 'rs_ss': 0, 'unhooked': 0}

    for fn in sorted(os.listdir(HOOKS)):
        if not fn.endswith('.cpp'):
            continue
        path = os.path.join(HOOKS, fn)
        raw = open(path, encoding='utf-8', newline='').read()
        nl = '\r\n' if '\r\n' in raw else '\n'
        lines = raw.split(nl)
        occ = {}
        changed = False
        for i, line in enumerate(lines):
            m = hook_re.match(line)
            if not m:
                continue
            indent, unhooked, kind, old_sub, comma_handler, handler, rest = m.groups()
            target = None
            reason = ''
            if kind in ('HOOK_RAW', 'HOOK_RAW_SHARED'):
                if (fn, old_sub) in RAW_MAP:
                    target = RAW_MAP[(fn, old_sub)]
                    reason = 'f3-nx raw hook'
                    stats['mapped'] += 1
                else:
                    stats['unhooked'] += 1
            else:
                h = handler.strip()
                rsm = rs_ss_re.match(h)
                if rsm:
                    gs, kind_rs, idx_s = rsm.groups()
                    idx = int(idx_s)
                    key = (f'{gs}{kind_rs}StateHook', idx)
                    target = (rs_map if kind_rs == 'Render' else ss_map).get(key)
                    if target:
                        reason = f'f3-nx {kind_rs}State[{idx}] {gs}'
                        stats['rs_ss'] += 1
                    else:
                        stats['unhooked'] += 1
                else:
                    idx = occ.get(h, 0)
                    occ[h] = idx + 1
                    target = HOOK_MAP.get((fn, h, idx))
                    if target:
                        reason = f'f3-nx {h}'
                        stats['mapped'] += 1
                    else:
                        stats['unhooked'] += 1

            # Strip trailing old katamari-nx comment for cleanliness
            clean_rest = re.sub(r'\s*//\s*katamari-nx:.*$', '', rest)
            base_kind = {'HOOK_SHARED': 'HOOK', 'HOOK_RAW_SHARED': 'HOOK_RAW'}.get(kind, kind)
            if target:
                if target in used:
                    raise RuntimeError(f'Duplicate hook target {target}: {used[target]} vs {(fn, handler)}')
                used[target] = (fn, handler or old_sub)
                if comma_handler:
                    new_line = f'{indent}BANJO_RENUT_{base_kind}({target}{comma_handler}){clean_rest}  // {reason}'
                else:
                    new_line = f'{indent}BANJO_RENUT_{base_kind}({target}){clean_rest}  // {reason}'
            else:
                if comma_handler:
                    new_line = f'{indent}BANJO_RENUT_UNHOOKED_{base_kind}({old_sub}{comma_handler}){clean_rest}  // f3-nx: unhooked'
                else:
                    new_line = f'{indent}BANJO_RENUT_UNHOOKED_{base_kind}({old_sub}){clean_rest}  // f3-nx: unhooked'
            if new_line != line:
                lines[i] = new_line
                changed = True
        if changed and not dry_run:
            open(path, 'w', encoding='utf-8', newline='').write(nl.join(lines))
    print(f'[hooks] {stats} (total active: {stats["mapped"] + stats["rs_ss"]})')

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    remap_offsets(dry_run=a.dry_run)
    remap_hooks(dry_run=a.dry_run)

if __name__ == '__main__':
    main()
