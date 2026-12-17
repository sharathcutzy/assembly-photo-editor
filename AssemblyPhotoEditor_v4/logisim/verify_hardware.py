"""Verify the actual Logisim circuit with vectors and a BMP round trip."""
import argparse
from hashlib import sha256
from pathlib import Path
import random
import re
import subprocess

from PIL import Image, ImageChops, ImageOps

from simulate_image import ROOT, simulate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--java", default="java")
    parser.add_argument("--jar", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=ROOT / "evidence")
    args = parser.parse_args()
    jar = args.jar.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    randomizer = random.Random(234)
    vectors = [(0, 0, 0), (255, 255, 255), (90, 150, 60), (255, 0, 0), (0, 255, 0), (0, 0, 255)]
    for value in range(256):
        vectors.extend(((value, 0, 255), (255, value, 0), (0, 255, value)))
    vectors.extend(tuple(randomizer.randrange(256) for _ in range(3)) for _ in range(4096))
    header = "R[8] G[8] B[8] InvR[8] InvG[8] InvB[8] Gray[8]"
    rows = [" ".join(f"0x{x:02x}" for x in (*rgb, *(255 - x for x in rgb), sum(rgb) // 3)) for rgb in vectors]
    vector_path = args.output / "pixel-vectors.txt"
    vector_path.write_text(header + "\n" + "\n".join(rows) + "\n", encoding="utf-8")
    version = subprocess.run([args.java, "-jar", str(jar), "--version"], capture_output=True,
                             text=True, check=True, timeout=20).stdout.strip()
    result = subprocess.run([args.java, "-jar", str(jar), "--no-splash", "--test-vector", "PixelCore",
                             str(vector_path), str(ROOT / "PixelCore.circ")], capture_output=True,
                            text=True, encoding="utf-8", errors="replace", check=True, timeout=90)
    assert re.search(rf"Passed:\s*{len(vectors)},\s*Failed:\s*0", result.stdout), result.stdout[-300:]
    (args.output / "Vector-Results.txt").write_text(result.stdout, encoding="utf-8")
    source, inverted, grayscale, addresses = simulate(args.java, jar, ROOT / "Hardware-Input.bmp", args.output)
    assert ImageChops.difference(inverted, ImageOps.invert(source)).getbbox() is None
    data = source.tobytes()
    reference = Image.new("RGB", source.size)
    reference.putdata([(sum(data[i:i+3]) // 3,) * 3 for i in range(0, len(data), 3)])
    assert ImageChops.difference(grayscale, reference).getbbox() is None
    for name, expected in (("Hardware-Invert.bmp", inverted), ("Hardware-Grayscale.bmp", grayscale)):
        with Image.open(args.output / name) as decoded:
            assert decoded.format == "BMP" and decoded.size == source.size
            assert ImageChops.difference(decoded.convert("RGB"), expected).getbbox() is None
    log = [version, "", f"JAR SHA-256 {sha256(jar.read_bytes()).hexdigest()}", "",
           f"PASS  {len(vectors):,} RGB test vectors matched all inversion and grayscale outputs",
           f"PASS  BMP input loaded into three ROMs and simulated over {addresses:,} addresses",
           f"PASS  All {source.width * source.height:,} inverted pixels matched independent byte inversion",
           f"PASS  All {source.width * source.height:,} grayscale pixels matched integer RGB mean",
           f"PASS  Both {source.width} x {source.height} BMP exports reopened with exact simulated pixels", ""]
    text = "\n".join(log)
    (args.output / "Logisim-Tests.txt").write_text(text, encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
