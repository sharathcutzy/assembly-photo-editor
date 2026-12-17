"""Run the editable Logisim pixel datapath over a BMP containing up to 4096 pixels."""
import argparse
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

from PIL import Image

ROOT = Path(__file__).resolve().parent


def component(circuit, library, name, x, y, **attributes):
    item = ET.SubElement(circuit, "comp", {"lib": str(library), "name": name, "loc": f"({x},{y})"})
    for key, value in attributes.items():
        ET.SubElement(item, "a", {"name": key, "val": str(value)})
    return item


def wire(circuit, start, end):
    ET.SubElement(circuit, "wire", {"from": f"({start[0]},{start[1]})", "to": f"({end[0]},{end[1]})"})


def make_rom_project(source, destination):
    tree = ET.parse(ROOT / "PixelCore.circ")
    project = tree.getroot()
    project.set("source", "5.1.0")
    project.find("main").set("name", "ImageDemo")
    circuit = project.find("circuit")
    circuit.set("name", "ImageDemo")
    for item in list(circuit):
        if item.tag == "comp" and item.get("name") == "Pin":
            if any(a.get("name") == "label" and a.get("val") in ("R", "G", "B") for a in item):
                circuit.remove(item)
    count = source.width * source.height
    bits = max(2, (count - 1).bit_length())
    component(circuit, 0, "Pin", 70, 600, width=bits, label="Address", facing="east")
    wire(circuit, (70, 600), (110, 600))
    component(circuit, 0, "Tunnel", 110, 600, width=bits, label="Address")
    pixels = source.tobytes()
    for channel, name in enumerate(("R", "G", "B")):
        x, y = 150 + channel * 340, 420
        values = pixels[channel::3]
        contents = f"addr/data: {bits} 8\n" + " ".join(f"{value:02x}" for value in values)
        component(circuit, 4, "ROM", x, y, addrWidth=bits, dataWidth=8,
                  appearance="classic", label="Source" + name, contents=contents)
        component(circuit, 0, "Tunnel", x - 40, y + 10, width=bits, label="Address")
        wire(circuit, (x - 40, y + 10), (x, y + 10))
        wire(circuit, (x + 240, y + 60), (x + 270, y + 60))
        component(circuit, 0, "Tunnel", x + 270, y + 60, width=8, label=name)
    ET.indent(project)
    tree.write(destination, encoding="utf-8", xml_declaration=True)
    return 1 << bits


def simulate(java, jar, input_path, output_dir):
    output_dir.mkdir(parents=True, exist_ok=True)
    with Image.open(input_path) as decoded:
        if decoded.format != "BMP":
            raise ValueError("Supply a BMP file")
        source = decoded.convert("RGB")
    if source.width * source.height > 4096:
        raise ValueError("Use a teaching fixture of at most 4096 pixels")
    circuit = output_dir / "ImageDemo.circ"
    addresses = make_rom_project(source, circuit)
    result = subprocess.run([str(java), "-jar", str(jar), "--tty", "table,hex", str(circuit)],
                            capture_output=True, text=True, encoding="utf-8", errors="replace",
                            check=True, timeout=90)
    (output_dir / "Simulation-Table.txt").write_text(result.stdout, encoding="utf-8")
    lines = result.stdout.strip().splitlines()
    columns = [re.sub(r"\[\d+\]$", "", value) for value in lines[0].split()]
    required = ("Address", "InvR", "InvG", "InvB", "Gray")
    if set(columns) != set(required) or len(lines) != addresses + 1:
        raise ValueError("Unexpected simulator table layout or row count")
    rows = [dict(zip(columns, [int(value, 16) for value in line.split()])) for line in lines[1:]]
    if [row["Address"] for row in rows] != list(range(addresses)):
        raise ValueError("Simulator addresses are missing or out of order")
    rows = rows[:source.width * source.height]
    inverted = Image.new("RGB", source.size)
    grayscale = Image.new("RGB", source.size)
    inverted.putdata([(row["InvR"], row["InvG"], row["InvB"]) for row in rows])
    grayscale.putdata([(row["Gray"],) * 3 for row in rows])
    inverted.save(output_dir / "Hardware-Invert.bmp")
    grayscale.save(output_dir / "Hardware-Grayscale.bmp")
    return source, inverted, grayscale, addresses


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--java", default="java")
    parser.add_argument("--jar", type=Path, required=True)
    parser.add_argument("--input", type=Path, default=ROOT / "Hardware-Input.bmp")
    parser.add_argument("--output", type=Path, default=ROOT / "evidence")
    args = parser.parse_args()
    source, _, _, addresses = simulate(args.java, args.jar.resolve(), args.input, args.output)
    print(f"Simulated {source.width * source.height:,} pixels over {addresses:,} ROM addresses")
    print(f"Saved two BMPs in {args.output.resolve()}")


if __name__ == "__main__":
    main()
