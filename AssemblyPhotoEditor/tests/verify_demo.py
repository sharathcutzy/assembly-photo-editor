"""Check a release export and convert the real SDL frame for the report."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops

parser = argparse.ArgumentParser()
parser.add_argument("input", type=Path)
parser.add_argument("exported", type=Path)
parser.add_argument("preview", type=Path)
parser.add_argument("evidence", type=Path)
args = parser.parse_args()

with Image.open(args.input) as source, Image.open(args.exported) as edited:
    source = source.convert("RGB")
    edited = edited.convert("RGB")
    assert source.size == edited.size == (801, 501)
    expected = Image.new("RGB", source.size)
    channels = list(source.tobytes())
    levels = [
        min(255, sum(channels[start:start + 3]) // 3 + 35)
        for start in range(0, len(channels), 3)
    ]
    expected.putdata([(level, level, level) for level in levels])
    assert ImageChops.difference(expected, edited).getbbox() is None, "Pixel mismatch"
    count = edited.width * edited.height
    print(f"PASS  Grayscale followed by brightness +35 matched all {count:,} exported pixels")
    args.evidence.mkdir(parents=True, exist_ok=True)
    source.save(args.evidence / "Original.png")
    edited.save(args.evidence / "Edited.png")

with Image.open(args.preview) as preview:
    assert preview.size == (1180, 714)
    preview.save(args.evidence / "Editor-Preview.png")
print("PASS  Saved SDL preview frame at 1180 x 714")

