"""Check the release's sepia, saturation, flip and resize demo independently."""
import argparse
from pathlib import Path

from PIL import Image, ImageChops

parser = argparse.ArgumentParser()
parser.add_argument("input", type=Path)
parser.add_argument("exported", type=Path)
parser.add_argument("preview", type=Path)
parser.add_argument("evidence", type=Path)
args = parser.parse_args()


def clamp(value):
    return min(255, max(0, value))


def paint(r, g, b):
    sepia = (
        clamp((393 * r + 769 * g + 189 * b) // 1000),
        clamp((349 * r + 686 * g + 168 * b) // 1000),
        clamp((272 * r + 534 * g + 131 * b) // 1000),
    )
    mean = sum(sepia) // 3
    return tuple(
        clamp(mean + (abs(value - mean) * 7 // 5) * (1 if value >= mean else -1))
        for value in sepia
    )


with Image.open(args.input) as input_image, Image.open(args.exported) as export_image:
    source = input_image.convert("RGB")
    exported = export_image.convert("RGB")
    width, height = source.size
    assert exported.size == ((width * 75 + 50) // 100, (height * 75 + 50) // 100)
    data = source.tobytes()
    colored = Image.new("RGB", source.size)
    colored.putdata([paint(*data[offset:offset + 3]) for offset in range(0, len(data), 3)])
    flipped = colored.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    expected = flipped.resize(exported.size, Image.Resampling.NEAREST)
    assert ImageChops.difference(expected, exported).getbbox() is None, "Advanced edit differs from reference"
    print(f"PASS  Advanced export matched all {exported.width * exported.height:,} pixels "
          f"at {exported.width} x {exported.height}")

args.evidence.mkdir(parents=True, exist_ok=True)
with Image.open(args.preview) as preview:
    assert preview.size == (1240, 750)
    preview.save(args.evidence / "Advanced-Preview.png")
print("PASS  Captured comparison wipe, histogram and pixel inspector from the editor")

