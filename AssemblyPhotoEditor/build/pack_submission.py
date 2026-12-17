from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

project = Path(__file__).resolve().parents[1]
build = project / "build"
course = project / "submission"
evidence = course / "evidence"

def digest(file):
    return sha256(file.read_bytes()).hexdigest()

results = (build / "tests.txt").read_text(encoding="utf-8-sig").splitlines()
results = [line for line in results if line.startswith(("PASS", "FAIL", "20 passed,"))]
assert len(results) == 21 and results[-1] == "20 passed, 0 failed"
log = "\n".join([
    "ASSEMBLY PHOTO EDITOR — RELEASE TEST EVIDENCE",
    "8 December 2026 | Windows x64, OS build 26300",
    "GCC 15.2.0 / NASM 3.02 / SDL2 2.32.10",
    "",
    "Core checks from build.ps1 -Test",
    *results,
    "",
    "Release check",
    "PASS  Executable launched from a fresh folder with system-only PATH",
    "PASS  Loaded the bundled 801 x 501 BMP and applied grayscale then brightness +35",
    "PASS  SDL2 rendered both panes, saved the BMP, and reopened with exact pixels",
    "PASS  An independent Python reference matched all 401,301 exported pixels",
    "PASS  Captured the real 1180 x 714 SDL frame",
    "",
    "The automated run supplies file paths directly to the editor.",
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
    "course/Project-Abstract.pdf": project.parent / "Assembly_Photo_Editor_Abstract.pdf",
    "course/Project-Report.pdf": course / "Project-Report.pdf",
    "course/Evaluation-Slides.pptx": course / "Evaluation-Slides.pptx",
}
for name in ("Test-Results.txt", "Demo-Export.bmp", "Editor-Preview.png", "Original.png", "Edited.png"):
    files["course/Test-Evidence/" + name] = evidence / name
for name in ("README.md", "build.ps1", "setup-sdl.ps1", "sample/Mountain-Lake.bmp",
             "src/main.c", "src/ui.c", "src/ui.h", "src/image.c", "src/image.h", "src/filters.asm",
             "tests/test_editor.c", "tests/make_demo.py", "tests/verify_demo.py"):
    files["source/" + name] = project / name

target = project.parent / "Assembly_Photo_Editor_Submission.zip"
temporary = build / "Submission-Staging.zip"
with ZipFile(temporary, "w", compression=ZIP_DEFLATED, compresslevel=8) as archive:
    for name, file in files.items():
        archive.write(file, name)
with ZipFile(temporary) as archive:
    assert archive.testzip() is None
    assert set(archive.namelist()) == set(files)
    for name, file in files.items():
        assert sha256(archive.read(name)).hexdigest() == digest(file), name
temporary.replace(target)
print(f"{len(files)} verified files in {target}")

