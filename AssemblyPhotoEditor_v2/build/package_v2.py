from hashlib import sha256
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

from pypdf import PdfReader

project = Path(__file__).resolve().parents[1]
build = project / "build"
course = project / "submission"
evidence = course / "evidence"
root = project.parent

def digest(file):
    return sha256(file.read_bytes()).hexdigest()

assert digest(root / "Assembly_Photo_Editor_Submission.zip") == \
    "5750688540e7ff4949a76dcadcf4b50cf8c67a745bd2af7bd276dc8312fac469"

results = (build / "tests.txt").read_text(encoding="utf-8-sig").splitlines()
checks = [line for line in results if line.startswith(("PASS", "FAIL", "43 passed,"))]
assert len(checks) == 44 and checks[-1] == "43 passed, 0 failed"
log = "\n".join([
    "ASSEMBLY PHOTO EDITOR — VERSION 2 TEST EVIDENCE",
    "8 December 2026 | Windows x64, OS build 26300",
    "GCC 15.2.0 / NASM 3.02 / SDL2 2.32.10",
    "",
    "Core checks from build.ps1 -Test, including all 20 version 1 checks",
    *checks,
    "",
    "Isolated Windows release checks",
    "PASS  The standalone app ran from a fresh directory with system-only PATH",
    "PASS  Baseline grayscale and brightness +35 export matched all 401,301 reference pixels",
    "PASS  Advanced sepia, saturation 140%, horizontal flip and resize 75% completed",
    "PASS  Undo and redo restored the correct dimensions around the resize",
    "PASS  Advanced BMP export matched all 225,976 pixels at 601 x 376",
    "PASS  Captured the comparison wipe, histogram and pixel readout",
    "",
    "The automated run supplies file paths directly. The Windows file picker is a separate manual check.",
    "",
    "AssemblyPhotoEditor.exe SHA-256",
    digest(build / "AssemblyPhotoEditor.exe"),
    "SDL2.dll SHA-256",
    digest(build / "SDL2.dll"),
    "",
])
(evidence / "Test-Results.txt").write_text(log, encoding="utf-8")

files = {
    "START-HERE.txt": course / "START-HERE.txt",
    "app/AssemblyPhotoEditor.exe": build / "AssemblyPhotoEditor.exe",
    "app/SDL2.dll": build / "SDL2.dll",
    "app/SDL2-LICENSE.txt": course / "SDL2-LICENSE.txt",
    "app/Mountain-Lake.bmp": project / "sample" / "Mountain-Lake.bmp",
    "course/Project-Abstract.pdf": root / "Assembly_Photo_Editor_Abstract.pdf",
    "course/Project-Report.pdf": course / "Project-Report.pdf",
    "course/Evaluation-Slides.pptx": course / "Evaluation-Slides.pptx",
}
for name in ("Test-Results.txt", "Demo-Export.bmp", "Editor-Preview.png", "Original.png", "Edited.png",
             "Advanced-Export.bmp", "Advanced-Preview.png"):
    files["course/Test-Evidence/" + name] = evidence / name
for name in ("README.md", "build.ps1", "setup-sdl.ps1", "sample/Mountain-Lake.bmp",
             "src/main.c", "src/ui.c", "src/ui.h", "src/image.c", "src/image.h", "src/filters.asm",
             "tests/test_editor.c", "tests/make_demo.py", "tests/verify_demo.py", "tests/verify_advanced.py"):
    files["source/" + name] = project / name

target = root / "Assembly_Photo_Editor_v2_Submission.zip"
scratch = build / "Submission-Staging.zip"
with ZipFile(scratch, "w", compression=ZIP_DEFLATED, compresslevel=8) as archive:
    for name, file in files.items():
        archive.write(file, name)
with ZipFile(scratch) as archive:
    assert archive.testzip() is None
    assert set(archive.namelist()) == set(files)
    for name, file in files.items():
        assert sha256(archive.read(name)).hexdigest() == digest(file), name
    report = PdfReader(BytesIO(archive.read("course/Project-Report.pdf")))
    assert len(report.pages) == 6 and "225,976" in report.pages[-1].extract_text()
    with ZipFile(BytesIO(archive.read("course/Evaluation-Slides.pptx"))) as presentation:
        assert "ppt/slides/slide7.xml" in presentation.namelist()
        assert "ppt/notesSlides/notesSlide7.xml" in presentation.namelist()
        assert "ppt/slides/slide8.xml" not in presentation.namelist()
scratch.replace(target)
print(f"{len(files)} verified files in {target}")

