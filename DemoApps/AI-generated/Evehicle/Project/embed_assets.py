"""Embed unchanged bitmap/setup bytes from the supplied asset bundle."""
import hashlib
from pathlib import Path
import sys
import zlib
image_path, output_path = map(Path, sys.argv[1:])
image = image_path.read_bytes()
assert hashlib.sha256(image).hexdigest() == '20b83fcb74e5c913e0b40842cc03d8a0a71f4f22fd6934dcff013b637c165525'
bitmap = image[4096:4096+1007448]
compressed = zlib.compress(bitmap, 9)
assert zlib.decompress(compressed) == bitmap
compressed += bytes((-len(compressed)) & 3)
parts = [('evehicle_host_bitmaps', compressed),
         ('evehicle_host_setup', image[1011584:1011584+836])]
with output_path.open('w', newline='\n') as output:
    output.write('/* Generated from the source asset bundle; EVE flash is not programmed. */\n#include <stdint.h>\n')
    output.write(f'const uint32_t evehicle_host_bitmap_bytes = {len(compressed)};\n')
    for name, data in parts:
        output.write(f'const uint8_t {name}[{len(data)}] = {{\n')
        for pos in range(0,len(data),24):
            output.write(','.join('0x%02x'%v for v in data[pos:pos+24])+',\n')
        output.write('};\n')
print('Embedded unchanged assets:', ', '.join(f'{name}={len(data)} bytes' for name,data in parts))
