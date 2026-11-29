#!/usr/bin/env python3
"""Minimal Android boot image v2 packer (no mkbootimg dependency).
Params follow BUILD_LOG.md Candidate A. Usage:
  pack_boot.py --kernel zImage --dtb x.dtb --ramdisk rd.gz -o boot.img"""
import argparse, hashlib, struct
a = argparse.ArgumentParser()
a.add_argument('--kernel', required=True); a.add_argument('--dtb', required=True)
a.add_argument('--ramdisk', required=True); a.add_argument('-o', required=True)
a.add_argument('--cmdline', default='bootopt=64S3,32S1,32S1 buildvariant=user')
a.add_argument('--board', default='CY-X657B-H6117-D')
a.add_argument('--pagesize', type=int, default=2048)
a.add_argument('--base', type=lambda x: int(x, 0), default=0x40000000)
a.add_argument('--kernel_offset', type=lambda x: int(x, 0), default=0x8000)
a.add_argument('--ramdisk_offset', type=lambda x: int(x, 0), default=0x11b00000)
a.add_argument('--no-container', action='store_true', help='embed bare FDT (stock uses MTK container)')
a.add_argument('--tags_offset', type=lambda x: int(x, 0), default=0x07880000)
a.add_argument('--dtb_offset', type=lambda x: int(x, 0), default=0x07880000)
a.add_argument('--os_version', default='11.0.0'); a.add_argument('--os_patch_level', default='2022-11')
g = a.parse_args()
rd = lambda p: open(p, 'rb').read()
k, r, d = rd(g.kernel), rd(g.ramdisk), rd(g.dtb)
if d[:4] == b'\xd0\x0d\xfe\xed' and not g.no_container:
    # MediaTek DTB container as in stock boot.img: 32B header + 32B entry, then the FDT at offset 64
    tot = 64 + len(d)
    d = struct.pack('>8I', 0xd7b7ab1e, tot, 32, 32, 1, 32, 2048, 0) + struct.pack('>8I', len(d), 64, 0, 0, 0, 0, 0, 0) + d
v = [int(x) for x in g.os_version.split('.')]; y, m = [int(x) for x in g.os_patch_level.split('-')]
osv = (((v[0] << 14) | (v[1] << 7) | v[2]) << 11) | (((y - 2000) << 4) | m)
cmd = g.cmdline.encode(); assert len(cmd) <= 511, 'cmdline too long'
sha = hashlib.sha1()
for blob in (k, r, b''):
    sha.update(blob); sha.update(struct.pack('<I', len(blob)))
sha.update(struct.pack('<I', 0))  # recovery_dtbo size (v1+)
sha.update(d); sha.update(struct.pack('<I', len(d)))
ident = sha.digest().ljust(32, b'\0')
hdr = b'ANDROID!' + struct.pack('<10I', len(k), g.base + g.kernel_offset, len(r), g.base + g.ramdisk_offset,
    0, 0, g.base + g.tags_offset, g.pagesize, 2, osv)
hdr += g.board.encode().ljust(16, b'\0') + cmd.ljust(512, b'\0') + ident + b'\0' * 1024
hdr += struct.pack('<IQI', 0, 0, 1660) + struct.pack('<IQ', len(d), g.base + g.dtb_offset)
assert len(hdr) == 1660, len(hdr)
pad = lambda b: b + b'\0' * (-len(b) % g.pagesize)
open(g.o, 'wb').write(pad(hdr) + pad(k) + pad(r) + pad(d))
print('wrote', g.o, 'kernel', len(k), 'ramdisk', len(r), 'dtb', len(d))
