from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

project = Path(__file__).resolve().parents[1]
root = project.parent
course = project / "submission"
evidence = course / "evidence"
build = project / "build"


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


core = (build / "tests.txt").read_text(encoding="utf-8-sig").strip()
release = (build / "release-results.txt").read_text(encoding="utf-8-sig").strip()
assert core.count("PASS  ") == 60 and core.endswith("60 passed, 0 failed")
assert "Both legacy BMP exports match" in release and "93,412" in release
(evidence / "Test-Results.txt").write_text(
    "Assembly Photo Editor v3 | Windows x64\n"
    "GCC 15.2.0 / NASM 3.02 / SDL2 2.32.10\n\n"
    + core + "\n\nWindows release workflows\n" + release +
    "\nThe selection workflow uses editor pointer events, then saves and reopens both exports. "
    "It checks original-file protection, undo with exact selection recovery and redo. "
    "The automated workflows supply paths directly to the editor.\n\n"
    + "AssemblyPhotoEditor.exe SHA-256  " + digest(build / "AssemblyPhotoEditor.exe") +
    "\nSDL2.dll SHA-256  " + digest(build / "SDL2.dll") + "\n", encoding="utf-8")
files = {
    "START-HERE.txt": course / "START-HERE.txt",
    "app/AssemblyPhotoEditor.exe": build / "AssemblyPhotoEditor.exe",
    "app/SDL2.dll": build / "SDL2.dll",
    "app/SDL2-LICENSE.txt": course / "SDL2-LICENSE.txt",
    "app/Mountain-Lake.bmp": project / "sample/Mountain-Lake.bmp",
    "course/Project-Abstract.pdf": root / "Assembly_Photo_Editor_Abstract.pdf",
    "course/Project-Report.pdf": course / "Project-Report.pdf",
    "course/Evaluation-Slides.pptx": course / "Evaluation-Slides.pptx",
}
for name in ("README.md", "build.ps1", "setup-sdl.ps1", "sample/Mountain-Lake.bmp"):
    files["source/" + name] = project / name
for directory in ("src", "tests"):
    for path in sorted((project / directory).iterdir()):
        if path.suffix in (".c", ".h", ".asm", ".py"):
            files["source/" + directory + "/" + path.name] = path
for file in evidence.iterdir():
    if file.is_file():
        files["course/Test-Evidence/" + file.name] = file
staging = build / "Submission-Staging.zip"
with ZipFile(staging, "w", ZIP_DEFLATED, compresslevel=8) as archive:
    for name, path in files.items():
        archive.write(path, name)
with ZipFile(staging) as archive:
    assert archive.testzip() is None and set(files) == set(archive.namelist())
    for name, path in files.items():
        assert sha256(archive.read(name)).hexdigest() == digest(path), name
target = root / "Assembly_Photo_Editor_v3_Submission.zip"
staging.replace(target)
print(f"{len(files)} files verified in {target.name}")

