from pathlib import Path

base = Path("AssemblyPhotoEditor/build")
target = Path("AssemblyPhotoEditor_v2/build")

def edit(code, old, new):
    assert code.count(old) == 1, old
    return code.replace(old, new, 1)

report = (base / "create_report.py").read_text(encoding="utf-8")
report = edit(report, 'label("BMP editing with x86-64 NASM",', 'label("Version 2 with eight x86-64 NASM filters",')
report = edit(report, "applying", "applying") if "applying" in report and report.count("applying") == 1 else report
report = edit(report, "A user can apply grayscale, inversion, brightness and contrast in sequence, then save the result as a BMP.",
    "The second release adds four assembly filters, six geometry tools, reversible edits, and a comparison view with a pixel inspector and histogram.")
report = edit(report, '["C image layer", "Load and convert the BMP, keep the original and working surfaces, and pass each row to NASM."]',
    '["C image layer", "Manage original and working surfaces, edit history, geometry transforms and dispatch of each row to NASM."]')
report = edit(report, 'header("ASSEMBLY IMPLEMENTATION", "Four filters in NASM")',
    'header("ASSEMBLY IMPLEMENTATION", "The original four NASM filters")')
report = edit(report, "All 20 automated checks passed.", "All 43 automated checks passed, including the 20 baseline checks.")
report = edit(report, "The evidence folder contains the test log, the executable hash, the PNG preview and the exported BMP.",
    "The evidence folder contains the test log and executable hash, plus captured previews and exports from both demonstration workflows.")
report = edit(report, "Filters run synchronously and only the current working image is stored. Reset restores the original working pixels.",
    "Filters run synchronously. The history keeps the current working frame and up to sixteen earlier frames, with memory-based eviction. Reset restores the original pixels and dimensions and can be undone.")
report = edit(report, "footer(5)\ncanvas.save()", '''footer(5)

header("VERSION 2", "Advanced filters and inspection")
y = 126
advanced = out / "evidence" / "Advanced-Preview.png"
advanced_height = body_width * 750 / 1240
canvas.drawImage(str(advanced), margin, height - y - advanced_height, body_width, advanced_height)
y = paragraph("Figure 2. Comparison wipe and histogram after sepia, saturation, horizontal flip and resize.",
              y + advanced_height + 9, font="TNR-Italic", size=10.5, leading=14, color=gray)
y = heading("New assembly routines", y + 15)
y = table([["Filter", "Operation"],
           ["Sepia", "Multiply RGB by a fixed coefficient matrix and clamp the resulting channels."],
           ["Threshold", "Compare the RGB sum with three times the cutoff. Write black or white."],
           ["Saturation", "Scale the signed deviation of each channel from the pixel mean."],
           ["Posterize", "Keep the selected high bits and spread their values over the full byte range."]],
          [107, body_width - 107], y)
y = paragraph("The geometry tools map output pixels to source coordinates for rotate, flip, crop and nearest-neighbour resize. History snapshots retain the corresponding image dimensions. A second independent comparison matched all <b>225,976 pixels</b> of the 601 × 376 advanced export after undo and redo.", y + 15)
assert y < 775
footer(6)
canvas.save()''')
(target / "create_report.py").write_text(report, encoding="utf-8")

slides = (base / "create_slides.mjs").read_text(encoding="utf-8")
slides = edit(slides, '"BMP editing with x86-64 NASM", 69, 392', '"Version 2 with eight NASM filters", 69, 392')
slides = edit(slides, '"Four filters, four pixel rules"', '"The original four filter rules"')
slides = edit(slides, '"20 automated checks passed"', '"43 automated checks passed"')
slides = edit(slides, '"Odd-width BMP row padding\\nFilter limits and contrast identity\\nSuccessive edits and failed saves"',
    '"Includes all 20 baseline checks\\nGeometry and bounded undo/redo\\nFour additional NASM filters"')
slides = edit(slides, 'const previews = path.join(build, "slide-previews");', '''const advanced = page("Version 2 adds reversible editing", "A second workflow used sepia, saturation, horizontal flip and resize");
await picture(advanced, "Advanced-Preview.png", "Version 2 comparison wipe with an intensity histogram and live pixel RGB values", 68, 199, 791, 477);
text(advanced, "Panel heading", "Verified result", 895, 232, 310, 47, 23, C.ink, true);
text(advanced, "Pixel count", "225,976", 892, 281, 314, 78, 45, C.emerald, true);
text(advanced, "Reference match", "pixels matched the independent reference at 601 × 376.", 895, 358, 310, 83, 18, C.muted);
text(advanced, "Edit history", "Undo restored the previous dimensions. Redo restored the resized image.", 895, 469, 310, 111, 18, C.ink);
notes(advanced, ["Apply sepia, saturation at 140%, horizontal flip and resize to 75%. Use undo and redo around the resize. Switch to the comparison wipe and point out the pixel RGB readout."],
  ["Submission test evidence: Test-Results.txt and Advanced-Export.bmp."]);

const previews = path.join(build, "slide-previews");''')
slides = edit(slides, "explicitTotalSlideCount: 6,", "explicitTotalSlideCount: 7,")
(target / "create_slides.mjs").write_text(slides, encoding="utf-8")

