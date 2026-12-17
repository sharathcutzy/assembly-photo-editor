from io import BytesIO
from pathlib import Path

from pypdf import PdfReader
from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.utils import ImageReader
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen.canvas import Canvas
from reportlab.platypus import Paragraph, Table, TableStyle

project = Path(__file__).resolve().parents[1]
out = project / "submission"
preview = out / "evidence" / "Editor-Preview.png"
logo = next(iter(PdfReader(project.parent / "CALC8_Abstract.pdf").pages[0].images)).image
logo_data = BytesIO()
logo.save(logo_data, "PNG")
logo_data.seek(0)

for name, filename in (("TNR", "times"), ("TNR-Bold", "timesbd"), ("TNR-Italic", "timesi")):
    pdfmetrics.registerFont(TTFont(name, f"C:/Windows/Fonts/{filename}.ttf"))
pdfmetrics.registerFontFamily("TNR", normal="TNR", bold="TNR-Bold", italic="TNR-Italic")
width, height = A4
margin, body_width = 52, width - 104
ink = colors.HexColor("#142725")
green = colors.HexColor("#175444")
gray = colors.HexColor("#455F57")
line = colors.HexColor("#CEDBD6")
pale = colors.HexColor("#EAF2EE")
white = colors.white
canvas = Canvas(str(out / "Project-Report.pdf"), pagesize=A4)
canvas.setTitle("Assembly Photo Editor — Experiential Learning Project Report")
canvas.setAuthor("Sharath Shivaraju, Poorna Tejas C, Saketh Kothapalli, Surya M B")

def label(text, x, top, size, font="TNR-Bold", color=ink, centered=False):
    canvas.setFont(font, size)
    canvas.setFillColor(color)
    draw = canvas.drawCentredString if centered else canvas.drawString
    draw(x, height - top - size, text)

def paragraph(text, top, x=margin, w=body_width, font="TNR", size=11.6,
              leading=16.8, color=ink, align=0):
    style = ParagraphStyle("text", fontName=font, fontSize=size, leading=leading,
                           textColor=color, alignment=align)
    item = Paragraph(text, style)
    _, actual = item.wrap(w, height)
    item.drawOn(canvas, x, height - top - actual)
    return top + actual

def heading(title, top):
    label(title, margin, top, 15, color=green)
    return top + 28

def table(rows, widths, top):
    def cell(value, head):
        return Paragraph(value, ParagraphStyle("cell", fontName="TNR-Bold" if head else "TNR",
                          fontSize=11, leading=14, textColor=white if head else ink))

    item = Table([[cell(v, i == 0) for v in row] for i, row in enumerate(rows)], colWidths=widths)
    item.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), green),
        ("ROWBACKGROUNDS", (0, 1), (-1, -1), [white, pale]),
        ("LINEBELOW", (0, 0), (-1, -1), 0.55, line),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("TOPPADDING", (0, 0), (-1, -1), 7),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 7),
        ("LEFTPADDING", (0, 0), (-1, -1), 9),
        ("RIGHTPADDING", (0, 0), (-1, -1), 9),
    ]))
    _, h = item.wrap(body_width, height)
    item.drawOn(canvas, margin, height - top - h)
    return top + h

def header(section, title):
    label(section, margin, 44, 10, color=green)
    label(title, margin, 61, 28)
    canvas.setStrokeColor(line)
    canvas.line(margin, height - 108, width - margin, height - 108)

def footer(page):
    canvas.setStrokeColor(line)
    canvas.line(margin, 42, width - margin, 42)
    label("Assembly Photo Editor", margin, height - 33, 9, "TNR", gray)
    label(str(page), width - margin - 4, height - 33, 9, "TNR", gray)
    canvas.showPage()

canvas.drawImage(ImageReader(logo_data), width / 2 - 46, height - 136, 92, 85, mask="auto")
label("RV COLLEGE OF ENGINEERING", width / 2, 149, 20, centered=True)
label("Bangalore - 560059", width / 2, 179, 12, centered=True)
label("EXPERIENTIAL LEARNING PROJECT REPORT", width / 2, 224, 12, color=green, centered=True)
label("Assembly Photo Editor", width / 2, 253, 33, centered=True)
label("Version 4 with image effects and a hardware companion", width / 2, 302, 16, "TNR-Italic", gray, centered=True)
paragraph("Applied Digital Logic Design and Computer Organization (CS234AI)<br/>Academic year 2026-27", 350,
          size=12, leading=19, align=TA_CENTER)
table([["Student", "USN"], ["Sharath Shivaraju", "1RZ25CS165"], ["Poorna Tejas C", "RVCE26BCS802"],
       ["Saketh Kothapalli", "1RZ25CS151"], ["Surya M B", "RVCE25BEC096"]], [body_width * .64, body_width * .36], 429)
paragraph("The Windows application opens a bitmap image, displays its original pixels beside a working copy, and edits that copy using x86-64 assembly. Users can draw a rectangle, apply eight assembly filters, use five C image effects or three looks, then crop to its bounds. Undo restores the preceding frame and its selection. The project connects a visible editing operation to the register arithmetic and memory access that produce it.",
          640, size=12, leading=18)
footer(1)

header("SYSTEM DESIGN", "From BMP input to export")
y = heading("Objective", 128)
y = paragraph("The editor demonstrates how a C application can call assembly routines to perform a complete image-processing task. The work covers file handling, two independent image buffers, row-wise processing, a desktop interface and a verified export to disk.", y)
y = heading("Image pipeline", y + 23)
box_w = (body_width - 24) / 3
for index, (title, subtitle) in enumerate([
    ("Open BMP", "Decode and convert to RGB24"),
    ("Apply NASM filter", "Change the working copy"),
    ("Preview and save", "Draw both views or export"),
]):
    x = margin + index * (box_w + 12)
    canvas.setFillColor(pale)
    canvas.rect(x, height - y - 72, box_w, 72, stroke=0, fill=1)
    label(title, x + 10, y + 12, 12, color=green)
    paragraph(subtitle, y + 34, x=x + 10, w=box_w - 20, size=10.6, leading=13)
    if index < 2:
        canvas.setStrokeColor(green)
        canvas.line(x + box_w + 2, height - y - 33, x + box_w + 10, height - y - 33)
        canvas.line(x + box_w + 7, height - y - 36, x + box_w + 10, height - y - 33)
        canvas.line(x + box_w + 7, height - y - 30, x + box_w + 10, height - y - 33)

y = heading("Implementation responsibilities", y + 97)
y = table([["Layer", "Responsibility"],
           ["Windows and SDL2", "Run the event loop, display the two images, open file pickers and handle user actions."],
           ["C image layer", "Manage original and working surfaces, edit history, geometry transforms and dispatch of each row to NASM."],
           ["NASM", "Loop over each row's pixel bytes, calculate the chosen filter and store the updated channels."],
           ["SDL2 BMP writer", "Encode the edited surface. The Windows app writes a temporary file and replaces the chosen destination after a successful write."]],
          [137, body_width - 137], y)
y = heading("Memory layout", y + 23)
y = paragraph("RGB24 stores the red, green and blue components in three consecutive bytes. The SDL2 surface pitch is the number of bytes from the start of one row to the start of the next. The C layer uses that pitch to locate each row. NASM receives the row address and pixel count, which keeps it from editing alignment bytes at the end of a row.", y)
assert y < 775
footer(2)

header("ASSEMBLY IMPLEMENTATION", "The original four NASM filters")
y = heading("C-to-assembly interface", 128)
y = paragraph("Under the Windows x64 calling convention, RCX carries the row pointer and EDX carries the pixel count. For brightness and contrast, R8D carries the signed level offset or the integer percentage. The routines use volatile registers and return directly to C. They edit the working buffer in place.", y)
y = heading("Algorithms and examples", y + 25)
y = table([["Filter", "Calculation", "Example"],
           ["Grayscale", "Take the integer average of R, G and B, then write the same value into all three channels.", "(90, 150, 60) becomes (100, 100, 100)."],
           ["Invert", "Compute 255 minus each channel value. The routine uses bytewise NOT.", "64 becomes 191."],
           ["Brightness", "Add a signed offset from -255 through +255 and clamp to 0-255.", "240 with +30 becomes 255."],
           ["Contrast", "Calculate 128 + ((channel - 128) × percentage) / 100. Round the division toward zero, then clamp.", "96 at 200% becomes 64."]],
          [88, 250, body_width - 338], y)
y = heading("Worked example", y + 25)
y = paragraph("For the input pixel <b>(90, 150, 60)</b>, MOVZX loads each byte as a wider integer so the sum 300 fits in EAX. DIV divides the sum by 3. The routine writes AL, which contains 100, to all three channels. It advances the pointer by three bytes and repeats until the row is complete.", y)
y = paragraph("The demo applies brightness +35 after grayscale. The same input pixel then ends as <b>(135, 135, 135)</b>. The contrast filter uses signed multiplication and division so pixel differences on either side of the midpoint keep their sign before clamping.", y + 16)
assert y < 775
footer(3)

header("VERIFICATION", "Captured output and test results")
y = 131
image_height = body_width * 714 / 1180
canvas.drawImage(str(preview), margin, height - y - image_height, body_width, image_height)
y = paragraph("Figure 1. SDL2 frame from the tested executable after grayscale and brightness +35.", y + image_height + 9,
              font="TNR-Italic", size=10.5, leading=14, color=gray)
y = heading("Observed results", y + 18)
y = table([["Check", "Observed result"],
           ["Filter arithmetic", "All 85 core checks passed, including the 60 checks from version 3. Brightness matched a C reference for all 256 channel values at all 511 offsets. Contrast matched at all 201 factors."],
           ["BMP conversion and export", "The 3 × 2 BMP fixture preserved channel order and orientation. The round trip matched expected RGB values on both rows."],
           ["Release run", "The x64 executable ran from a fresh directory with system-only PATH. It opened, edited, rendered, saved and reopened the 801 × 501 sample."],
           ["Independent comparison", "Python compared the exported BMP against its own arithmetic reference. All 401,301 pixels matched."]],
          [137, body_width - 137], y)
y = paragraph("The evidence folder contains the test log and executable hash, plus captured previews and exports from all four demonstration workflows.", y + 15)
assert y < 775
footer(4)

header("DELIVERY", "Build, demo and limitations")
y = heading("Build and run", 128)
y = paragraph("The release uses a Windows x64 build with MinGW-w64 GCC 15.2.0, NASM 3.02 and SDL2 2.32.10. The runnable folder contains the executable, SDL2.dll and a sample BMP. The source folder contains the C and NASM files, dependency setup and build scripts, tests and exact build instructions.", y)
y = heading("Demonstration sequence", y + 22)
for step in [
    "1. Launch the packaged editor on the team Windows laptop and open Mountain-Lake.bmp.",
    "2. Click Select area, drag over the lake and apply sepia followed by brightness.",
    "3. Crop the selection. Undo to restore the full image and outline, then redo and save the crop.",
    "4. Open the saved BMP and compare its dimensions with the selected area.",
]:
    y = paragraph(step, y) + 5

y = heading("Scope and limitations", y + 20)
y = paragraph("The verified input and output are uncompressed 24-bit BMPs. Grayscale gives red, green and blue equal weight. Filters run synchronously. The history keeps the current working frame and up to sixteen earlier frames, with memory-based eviction. Reset restores the original pixels and dimensions and can be undone. The automated release run supplies paths directly and the target laptop should be used for the in-person rehearsal.", y)
y = heading("References", y + 22)
for name, url in [
    ("SDL2 BMP loading and decoding", "https://wiki.libsdl.org/SDL2/SDL_LoadBMP"),
    ("SDL2 BMP saving", "https://wiki.libsdl.org/SDL2/SDL_SaveBMP"),
    ("Microsoft Windows x64 calling convention", "https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention"),
    ("NASM Win64 object format", "https://www.nasm.us/doc/nasm09.html"),
]:
    y = paragraph(f'<a href="{url}" color="#175444"><u>{name}</u></a>', y, size=11, leading=17)
assert y < 775
footer(5)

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
header("VERSION 3", "Selective editing and exact crop")
y = 124
capture = out / "evidence" / "Selection-Preview.png"
frame_h = body_width * 750 / 1240
canvas.drawImage(str(capture), margin, height - y - frame_h, body_width, frame_h)
y = paragraph("Figure 3. Undo restored the 801 × 501 working image and its rectangle after a crop. The original appears at left. The selected area at right has sepia and brightness +35.", y + frame_h + 8, font="TNR-Italic", size=10.5, leading=14, color=gray)
y = heading("Filtering inside a rectangle", y + 17)
y = paragraph("C maps the drag into working-image coordinates after zoom and pan. For a selection with left edge x, each assembly call starts at the row address plus 3 × x bytes and receives the selection width. Only the selected rows are visited. The outline is drawn on the preview.", y)
y = heading("Verification on the sample", y + 17)
y = table([["Action", "Observed result"],
           ["Apply two filters", "At (111, 252), a 484 × 193 rectangle received sepia and brightness +35. All 401,301 output pixels matched a reference built independently from the source."],
           ["Crop, undo and redo", "The crop matched all 93,412 expected pixels. Undo recovered the filtered full frame and the same bounds. Redo recovered the exact crop."],
           ["Repeat prior demos", "The baseline and advanced BMP exports matched both version 2 file hashes."]], [124, body_width - 124], y)
assert y < 781
footer(7)
header("VERSION 4", "Effects and one-click looks")
y = 124
frame_h = body_width * 750 / 1240
canvas.drawImage(str(out / "evidence" / "Effects-Preview.png"), margin, height - y - frame_h, body_width, frame_h)
y = paragraph("Figure 4. The editor restored the full image and selected region after applying the Vintage look, selected effects and Vivid, then undoing a crop.", y + frame_h + 8, font="TNR-Italic", size=10.5, leading=14, color=gray)
y = heading("Implementation and image boundaries", y + 17)
y = paragraph("Five C effects implement a 3 × 3 mean blur, four-neighbor sharpen, absolute Laplacian edges, diagonal emboss and automatic per-channel contrast. Every output pixel reads the unchanged input to that effect. Sampling beyond an image edge repeats the nearest pixel. A selected effect can read neighbors outside its rectangle, while writes remain inside the rectangle.", y)
y = heading("Atomic looks and verification", y + 17)
y = paragraph("Vintage combines NASM sepia and contrast at 110%. Monochrome combines mean grayscale and contrast at 125%. Vivid uses saturation at 140% and contrast at 110%. Each look commits once, so one Undo restores its input and selection. The 25 new checks cover fixed RGB answers, selected regions, constant channels, invalid operations and one-pixel images.", y)
y = paragraph("The fourth release workflow applies Vintage, selected blur, sharpen and auto contrast, then Vivid. Edge detection and emboss are applied and undone during the same run. The final full frame matched all 401,301 reference pixels, and the exact crop matched all 93,412 pixels.", y + 14)
assert y < 781
footer(8)

header("LOGISIM COMPANION", "The same pixel arithmetic in gates")
y = heading("Circuit implementation", 128)
y = paragraph("The companion uses Logisim-evolution 5.1.0. PixelCore accepts 8-bit red, green and blue inputs. Three 8-bit NOT gates produce the inverted channels. The grayscale path widens each channel to 10 bits, adds the three values and divides by three, then returns the 8-bit quotient. The maximum sum is 765, which fits in ten bits.", y)
y = heading("Image demonstration", y + 22)
y = paragraph("The supplied script prepares a 64 × 40 BMP as ROM contents, runs the image circuit in Logisim and reconstructs grayscale and inverted BMPs from the simulated output. Each output has 2,560 pixels. The host script handles BMP encoding, while the circuit computes the output pixel values.", y)
y = heading("How it supports the course demo", y + 22)
y = paragraph("Open PixelCore.circ to inspect the data paths or change the RGB input pins. For (90, 150, 60), the grayscale value is 100 and the inverted RGB is (165, 105, 195). Trace the wider sum bus to explain overflow prevention. Compare that result with the corresponding NASM routines in the Windows editor.", y)
y = heading("Run and inspect", y + 22)
y = paragraph("The logisim folder includes the circuits, generator, test vectors, output BMPs and simulation evidence. Its README gives the tested Java runtime requirement and the exact reproduction commands. The Windows editor provides the desktop file dialogs and editing history. The companion demonstrates the pixel arithmetic as a digital circuit.", y)
y = heading("Primary source", y + 22)
y = paragraph('<a href="https://github.com/logisim-evolution/logisim-evolution/releases/tag/v5.1.0" color="#175444"><u>Logisim-evolution 5.1.0 release and downloads</u></a>', y)
assert y < 781
footer(9)
header("LOGISIM VERIFICATION", "Simulated images and test evidence")
y = 134
comparison_h = body_width * 287 / 1056
canvas.drawImage(str(project / "logisim" / "evidence" / "Hardware-Comparison.png"), margin,
                 height - y - comparison_h, body_width, comparison_h)
y = paragraph("Figure 5. Original BMP pixels at left, inversion from the simulated circuit in the center, and simulated mean grayscale at right. The enlarged pixels show the compact 64 × 40 demonstration image.", y + comparison_h + 10, font="TNR-Italic", size=10.5, leading=14, color=gray)
y = heading("Observed simulation results", y + 23)
y = table([["Check", "Observed result"],
           ["Arithmetic vectors", "4,870 RGB inputs matched all inversion and grayscale output values in the actual Logisim simulator."],
           ["ROM image stream", "The 12-bit address input enumerated 4,096 addresses. The BMP contains the first 2,560 output pixels in row order."],
           ["Inverted BMP", "Every one of the 2,560 RGB pixels matched byte inversion."],
           ["Grayscale BMP", "Every one of the 2,560 pixels matched the integer RGB mean."],
           ["Round trip", "Both exported BMPs reopened with exactly the simulator output values."]], [135, body_width - 135], y)
y = heading("Reproduce and explain", y + 24)
y = paragraph("Use the Java and Logisim versions documented in logisim/README.md, then run verify_hardware.py with the JAR path. Open PixelCore.circ in the graphical simulator to trace the NOT gates and the ten-bit sum. The evidence directory retains the test vectors, simulator output and images for evaluation.", y)
assert y < 781
footer(10)
canvas.save()

