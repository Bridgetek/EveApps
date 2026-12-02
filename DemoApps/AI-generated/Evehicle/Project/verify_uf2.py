"""Verify RP2040 UF2 blocks and compare all payload bytes with the sibling BIN."""
import argparse
import hashlib
import struct
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('uf2', type=Path)
parser.add_argument('--bin', dest='binary', type=Path)
args = parser.parse_args()
uf = args.uf2.read_bytes()
binary = (args.binary or args.uf2.with_suffix('.bin')).read_bytes()
assert len(uf) % 512 == 0 and uf
blocks = len(uf) // 512
payload = bytearray()
for i in range(blocks):
    v = struct.unpack_from('<8I', uf, i * 512)
    assert v[:2] == (0x0A324655, 0x9E5D5157), f'Bad magic at block {i}'
    assert v[2] & 0x2000 and v[7] == 0xE48BFF56, 'Not RP2040 family'
    assert v[3] == 0x10000000 + i * 256, 'Unexpected flash address'
    assert v[4:7] == (256, i, blocks), 'Invalid payload size or block sequence'
    assert struct.unpack_from('<I', uf, (i + 1) * 512 - 4)[0] == 0x0AB16F30
    payload += uf[i * 512 + 32:i * 512 + 288]
assert payload[:len(binary)] == binary, 'UF2 does not match linked BIN'
assert not any(payload[len(binary):]), 'Unexpected nonzero padding'
print(f'PASS: {blocks} UF2 blocks, RP2040 family, contiguous addresses, exact linked BIN payload')
print(f'UF2: {len(uf)} bytes ({len(uf)/1024:.1f} KiB); BIN: {len(binary)} bytes')
print('SHA256:', hashlib.sha256(uf).hexdigest())
