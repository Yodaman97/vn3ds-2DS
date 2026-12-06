#!/usr/bin/env python3
"""Prepare a fork update manifest. Never uploads or publishes a release."""
import argparse, hashlib, pathlib, re, struct
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('binary',type=pathlib.Path);p.add_argument('--version',required=True)
p.add_argument('--channel',choices=['stable','development'],required=True)
p.add_argument('--hardware-verified',action='store_true',help='Only after user-confirmed physical acceptance')
p.add_argument('--notes',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True)
a=p.parse_args();data=a.binary.read_bytes();notes=a.notes.read_text()
if not re.fullmatch(r'v0\.(?:3\.[3-9]|4\.0)(?:-test)?',a.version):p.error('Unsupported version; maximum authorized roadmap is v0.4.0')
if (a.channel=='development') != a.version.endswith('-test'):p.error('Development uses -test; stable uses release versions')
if a.channel=='stable' and not a.hardware_verified:p.error('Stable requires confirmed hardware acceptance')
if len(notes.encode())>=2048 or any(ord(c)<32 and c not in '\n\t' for c in notes):p.error('Release notes must be under 2048 bytes with no control characters')
if not 64<=len(data)<=16*1024*1024 or data[:4]!=b'3DSX' or b'VN3DS-2DS:fork-executable:1' not in data:p.error('Not a supported fork executable')
a.output.write_text(f'vn3ds-2ds-update-1 Yodaman97/vn3ds-2DS {a.channel} {a.version} {len(data)} {hashlib.sha256(data).hexdigest()} {int(a.hardware_verified)}\n'+notes)
print(a.output)
