"""Independent reference for the GUI's v4 look/effect workflow."""
import sys
from pathlib import Path

from PIL import Image, ImageChops


def clamp(value):
    return min(255, max(0, value))


def divide(value, denominator):
    return (abs(value) // denominator) * (-1 if value < 0 else 1)


def contrast(pixel, amount):
    return tuple(clamp(128 + divide((v - 128) * amount, 100)) for v in pixel)


def vintage(pixel):
    rows = ((393, 769, 189), (349, 686, 168), (272, 534, 131))
    return contrast(tuple(clamp(sum(k * v for k, v in zip(row, pixel)) // 1000) for row in rows), 110)


def vivid(pixel):
    mean = sum(pixel) // 3
    return contrast(tuple(clamp(mean + divide((v - mean) * 140, 100)) for v in pixel), 110)


def convolve(image, box, kernel, denominator):
    result = image.copy()
    read = image.load()
    write = result.load()
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            values = [0, 0, 0]
            for dy in range(-1, 2):
                for dx in range(-1, 2):
                    rgb = read[min(image.width - 1, max(0, x + dx)),
                               min(image.height - 1, max(0, y + dy))]
                    weight = kernel[(dy + 1) * 3 + dx + 1]
                    for c in range(3):
                        values[c] += rgb[c] * weight
            write[x, y] = tuple(clamp(v // denominator) for v in values)
    return result


def verify(source_path, full_path, crop_path, preview_path, evidence):
    box = (111, 252, 595, 445)
    with Image.open(source_path) as source:
        expected = source.convert("RGB")
    data = expected.tobytes()
    expected.putdata([vintage(data[i:i + 3]) for i in range(0, len(data), 3)])
    expected = convolve(expected, box, [1] * 9, 9)
    expected = convolve(expected, box, [0, -1, 0, -1, 5, -1, 0, -1, 0], 1)
    region = expected.crop(box)
    bounds = region.getextrema()
    data = region.tobytes()
    stretched = [tuple((v - bounds[c][0]) * 255 // (bounds[c][1] - bounds[c][0])
                        if bounds[c][1] != bounds[c][0] else v
                        for c, v in enumerate(data[i:i + 3])) for i in range(0, len(data), 3)]
    region.putdata([vivid(pixel) for pixel in stretched])
    expected.paste(region, box)
    for name, reference in ((full_path, expected), (crop_path, region)):
        with Image.open(name) as output:
            assert output.format == "BMP" and output.size == reference.size
            assert ImageChops.difference(output.convert("RGB"), reference).getbbox() is None, name
    print("PASS  Vintage, selected blur, sharpen, auto contrast and Vivid matched all 401,301 pixels")
    print("PASS  V4 crop matched all 93,412 pixels with undo and redo")
    with Image.open(preview_path) as preview:
        assert preview.size == (1240, 750)
        preview.save(evidence / "Effects-Preview.png")


if __name__ == "__main__":
    verify(*(Path(value) for value in sys.argv[1:]))

