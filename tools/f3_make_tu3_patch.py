#!/usr/bin/env python3
"""f3-nx 1.0.2: the conversion of a disc's own Fallout 3 executable (version 1) to title update 3's (version 301).

The NRO is recompiled from title update 3's executable (app/assets/default.xex, version 301). A dump of a disc alone
has the disc's executable (version 1, the same media ID 66420EB4), whose image has other code and data addresses;
title update 3 (a default.xexp in the console's Cache) turns it into the port's build. This tool makes what the port
needs to do the same without the update: title update 3's XEX header and a zstd patch of its image made against the
disc's image (zstd's "patch from": the disc's raw image as the dictionary). The port applies it when it loads a
version 1 executable and finds no default.xexp (app/src/f3_tu3_convert.cpp).

Both images are the raw basefiles (decrypted, basic compression expanded), as the SDK has them before it resolves
imports (XexModule::ReadImageBasicCompressed). The output is out/f3_tu3_patch.bin, embedded in the NRO when it exists
(app/CMakeLists.txt). Nothing of the game is in the repository: the inputs are your own executables in app/assets/.

Usage: python tools/f3_make_tu3_patch.py [--tu3 app/assets/default.xex] [--disc app/assets/default_v1.xex]
                                         [--out out/f3_tu3_patch.bin]
Needs: the zstandard and xxhash Python modules, and openssl (the disc's executable is AES-encrypted).
"""
import argparse
import os
import struct
import subprocess
import sys

import xxhash
import zstandard

RETAIL_KEY = bytes.fromhex('20B185A59D28FDC340583FBB0896BF91')
MAGIC = b'F3T3'
FORMAT = 1
TITLE_ID = 0x425307D5
MEDIA_ID = 0x66420EB4


def aes_decrypt(mode, key, data, iv=None):
    args = ['openssl', 'enc', '-d', '-aes-128-' + mode, '-K', key.hex(), '-nopad']
    if iv is not None:
        args += ['-iv', iv.hex()]
    return subprocess.run(args, input=data, capture_output=True, check=True).stdout


def read_xex(path):
    """(header bytes, raw image, execution info) of an XEX2 with basic compression."""
    d = open(path, 'rb').read()
    if d[:4] != b'XEX2':
        sys.exit(f'{path}: not an XEX2 file')
    header_size, = struct.unpack('>I', d[8:12])
    security, = struct.unpack('>I', d[16:20])
    count, = struct.unpack('>I', d[20:24])
    file_format = execution = None
    for i in range(count):
        key, value = struct.unpack('>II', d[24 + i * 8:32 + i * 8])
        if key == 0x000003FF:
            file_format = value
        elif key == 0x00040006:
            execution = struct.unpack('>IIII', d[value:value + 16])
    if file_format is None or execution is None:
        sys.exit(f'{path}: no file format or execution info header')
    info_size, encryption, compression = struct.unpack('>IHH', d[file_format:file_format + 8])
    if compression != 1:
        sys.exit(f'{path}: compression {compression}, only basic (1) is handled')
    blocks = [struct.unpack('>II', d[file_format + 8 + i * 8:file_format + 16 + i * 8])
              for i in range((info_size - 8) // 8)]
    image_size, = struct.unpack('>I', d[security + 4:security + 8])
    payload = d[header_size:]
    if encryption == 1:
        session_key = aes_decrypt('ecb', RETAIL_KEY, d[security + 0x150:security + 0x160])
        payload = aes_decrypt('cbc', session_key, payload[:len(payload) // 16 * 16], b'\0' * 16)
    elif encryption != 0:
        sys.exit(f'{path}: encryption {encryption}')
    image = bytearray()
    at = 0
    for data_size, zero_size in blocks:
        image += payload[at:at + data_size]
        at += data_size
        image += b'\0' * zero_size
    image += b'\0' * max(0, image_size - len(image))  # the loader's allocation is zeroed past the blocks
    return d[:header_size], bytes(image[:image_size]), execution


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--tu3', default=os.path.join(root, 'app', 'assets', 'default.xex'))
    ap.add_argument('--disc', default=os.path.join(root, 'app', 'assets', 'default_v1.xex'))
    ap.add_argument('--out', default=os.path.join(root, 'out', 'f3_tu3_patch.bin'))
    ap.add_argument('--level', type=int, default=22)
    a = ap.parse_args()

    tu3_header, tu3_image, tu3_exec = read_xex(a.tu3)
    disc_header, disc_image, disc_exec = read_xex(a.disc)
    for name, (media, version, _, title), want in (('tu3', tu3_exec, 0x301), ('disc', disc_exec, 0x1)):
        if title != TITLE_ID or media != MEDIA_ID or version != want:
            sys.exit(f'--{name}: title {title:08X}, media {media:08X}, version {version:X}; expected title '
                     f'{TITLE_ID:08X}, media {MEDIA_ID:08X}, version {want:X}')

    dictionary = zstandard.ZstdCompressionDict(disc_image, dict_type=zstandard.DICT_TYPE_RAWCONTENT)
    params = zstandard.ZstdCompressionParameters.from_level(a.level, window_log=26, enable_ldm=True,
                                                            ldm_hash_log=20, write_checksum=True,
                                                            write_content_size=True)
    image_patch = zstandard.ZstdCompressor(dict_data=dictionary, compression_params=params).compress(tu3_image)
    header_zst = zstandard.ZstdCompressor(level=19, write_checksum=True).compress(tu3_header)
    # The port decompresses with the same raw dictionary (ZSTD_dct_rawContent): checked here.
    back = zstandard.ZstdDecompressor(dict_data=dictionary, max_window_size=1 << 27).decompress(image_patch)
    if back != tu3_image:
        sys.exit('the patch does not give the TU3 image back')

    blob = MAGIC + struct.pack('<IIIQQIII', FORMAT, len(disc_image), len(tu3_image),
                               xxhash.xxh3_64_intdigest(disc_image), xxhash.xxh3_64_intdigest(tu3_image),
                               len(tu3_header), len(header_zst), len(image_patch))
    blob += header_zst + image_patch
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    with open(a.out, 'wb') as f:
        f.write(blob)
    print(f'{a.out}: {len(blob)} bytes (TU3 header {len(tu3_header)} -> {len(header_zst)}, image patch '
          f'{len(image_patch)}; disc image {len(disc_image):#x}, TU3 image {len(tu3_image):#x})')


if __name__ == '__main__':
    main()
