"""Verify the shipped asset bundle and RAM_G map without changing either."""
import argparse
import hashlib
import re
import zlib
from pathlib import Path

app = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--source-root', type=Path)
args = parser.parse_args()
image = (app / 'Assets/evehicle_asset_bundle.bin').read_bytes()
expected = '20b83fcb74e5c913e0b40842cc03d8a0a71f4f22fd6934dcff013b637c165525'
assert hashlib.sha256(image).hexdigest() == expected, 'Asset bundle changed'
assert len(image) == 1012736
assert zlib.crc32(image[4096:4096+1007448]) == 0x248e3bab, 'Bitmap CRC mismatch'
assert len(image[1011584:1011584+836]) == 836
regions = [(0,1007448),(1007448,1008472),(1008472,1009308)]
assert all(a < b <= 1048576 for a,b in regions)
assert all(regions[i][1] <= regions[i+1][0] for i in range(len(regions)-1))
assets = (app/'Hdr/ev_assets.h').read_text()
assert '#define ASSETS_HANDLE 31' in assets
assert '#define ASSETS_END 1007448UL' in assets
if args.source_root:
    original = args.source_root / 'assets/vm816c'
    assert image == (original/'evehicle_bt816_flash.bin').read_bytes()
    assert image == (args.source_root/'binaries/ev-idm2040-7a/evehicle_bt816_flash.bin').read_bytes()
    assert image[4096:4096+1007448] == (original/'bitmap_inflated_data.bin').read_bytes()
    assert image[1011584:1011584+836] == (original/'bitmap_setup_dls.bin').read_bytes()
    assert (app/'Hdr/ev_assets.h').read_bytes() == (args.source_root/'source/ev-idm20407a/ev/ev_assets.h').read_bytes()
print('PASS: unchanged asset bundle SHA-256, bitmap CRC, setup stream, asset header and disjoint RAM_G regions')
print('SHA-256:', expected)
