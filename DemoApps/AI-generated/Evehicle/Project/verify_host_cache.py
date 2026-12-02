"""Check that the linked Pico BIN contains the exact lossless asset cache."""
import argparse
import zlib
from pathlib import Path
parser = argparse.ArgumentParser()
parser.add_argument('binary', type=Path)
args = parser.parse_args()
app = Path(__file__).resolve().parents[1]
image = (app/'Assets/evehicle_asset_bundle.bin').read_bytes()
original = image[4096:4096+1007448]
setup = image[1011584:1011584+836]
compressed = zlib.compress(original,9)
binary = args.binary.read_bytes()
pos = binary.find(compressed)
assert pos >= 0, 'Compressed asset cache missing from linked firmware'
assert zlib.decompress(binary[pos:]) == original, 'Compiled cache differs from original'
assert binary.find(setup) >= 0, 'Setup command stream missing from linked firmware'
assert len(binary) < 8*1024*1024, 'Firmware exceeds selected IDM2040 program flash'
print(f'PASS: {len(compressed)} compressed bytes restore all {len(original)} original bytes; setup {len(setup)} bytes exact')
print(f'Linked BIN: {len(binary)} bytes; selected IDM2040 flash: 8388608 bytes')
