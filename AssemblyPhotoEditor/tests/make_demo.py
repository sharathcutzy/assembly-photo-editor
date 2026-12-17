"""Generate the original BMP used in the demo and GUI test."""

from pathlib import Path

from PIL import Image, ImageDraw

WIDTH, HEIGHT = 801, 501
image = Image.new("RGB", (WIDTH, HEIGHT))
draw = ImageDraw.Draw(image)
for y in range(HEIGHT):
    if y < 295:
        t = y / 295
        rgb = tuple(round(a + (b - a) * t) for a, b in zip((30, 75, 109), (231, 142, 123)))
    else:
        t = (y - 295) / (HEIGHT - 295)
        rgb = tuple(round(a + (b - a) * t) for a, b in zip((55, 135, 142), (13, 62, 91)))
    draw.line((0, y, WIDTH, y), fill=rgb)

draw.ellipse((571, 74, 693, 196), fill=(248, 197, 137))
draw.polygon([(0, 287), (108, 160), (160, 224), (258, 124), (420, 281),
              (511, 211), (613, 269), (684, 230), (801, 275), (801, 302), (0, 302)],
             fill=(53, 55, 94))
draw.polygon([(108, 160), (154, 217), (119, 200), (102, 204), (87, 191)],
             fill=(192, 193, 211))
draw.polygon([(258, 124), (331, 196), (273, 172), (249, 180), (216, 169)],
             fill=(212, 196, 208))
draw.polygon([(0, 289), (81, 253), (158, 271), (224, 244), (302, 272),
              (394, 288), (492, 270), (540, 278), (605, 291), (801, 273), (801, 321), (0, 322)],
             fill=(29, 67, 80))
for i in range(21):
    y = 327 + i * 6
    half = 29 + (i * 9) % 77
    draw.line((613 - half + i * 2, y, 613 + half + i * 2, y),
              fill=(161 - i * 3, 142 - i, 113 + i), width=2)
draw.polygon([(0, 390), (102, 370), (188, 390), (250, 429), (327, 473),
              (371, 501), (0, 501)], fill=(22, 69, 65))
draw.polygon([(0, 423), (103, 405), (227, 446), (316, 501), (0, 501)],
             fill=(16, 54, 52))
draw.polygon([(801, 422), (738, 439), (698, 468), (635, 501), (801, 501)],
             fill=(19, 61, 58))
for x, baseline, size in [(27, 471, 83), (57, 475, 114), (100, 456, 82),
                          (143, 475, 92), (182, 482, 57), (748, 478, 57), (781, 477, 94)]:
    draw.rectangle((x - 3, baseline - 42, x + 3, baseline), fill=(9, 36, 40))
    for offset, length, width in [(0, 57, 20), (19, 60, 26), (34, 63, 29)]:
        top = baseline - size + offset
        draw.polygon([(x, top), (x - width, top + length), (x + width, top + length)],
                     fill=(9, 36 + width // 3, 40 + width // 3))

target = Path(__file__).resolve().parents[1] / "sample" / "Mountain-Lake.bmp"
target.parent.mkdir(exist_ok=True)
image.save(target)
print(target)
