"""Compare both v3 BMPs to a pixel reference built from the original demo."""
import sys
from pathlib import Path

from PIL import Image, ImageChops


def main(source_path, full_path, crop_path, preview_path, evidence):
    box = (111, 252, 595, 445)  # Inclusive start and exclusive end in the 801 x 501 fixture
    with Image.open(source_path) as source:
        expected = source.convert("RGB")
    assert expected.size == (801, 501)
    region = expected.crop(box)
    coefficients = ((393, 769, 189), (349, 686, 168), (272, 534, 131))
    edited = []
    pixels = region.tobytes()
    for offset in range(0, len(pixels), 3):
        rgb = pixels[offset:offset + 3]
        edited.append(tuple(min(255, sum(k * c for k, c in zip(row, rgb)) // 1000 + 35)
                            for row in coefficients))
    region.putdata(edited)
    expected.paste(region, box)
    for path, reference in ((full_path, expected), (crop_path, region)):
        with Image.open(path) as result:
            assert result.size == reference.size and result.format == "BMP", path
            assert ImageChops.difference(result.convert("RGB"), reference).getbbox() is None, path
    print("PASS  Selected sepia and brightness matched all 401,301 image pixels")
    print("PASS  Exact off-center crop matched all 93,412 pixels at 484 x 193")
    evidence.mkdir(parents=True, exist_ok=True)
    with Image.open(preview_path) as preview:
        assert preview.size == (1240, 750)
        preview.save(evidence / "Selection-Preview.png")


if __name__ == "__main__":
    main(*(Path(arg) for arg in sys.argv[1:]))

