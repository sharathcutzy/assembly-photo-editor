"""Exercise a Windows release in an isolated folder. Requires Python and Pillow."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path, help="Folder containing the EXE and SDL2.dll")
    parser.add_argument("sample", type=Path, help="Bundled Mountain-Lake.bmp")
    parser.add_argument("evidence", type=Path, help="Folder for captures and verified BMPs")
    args = parser.parse_args()
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    scripts = Path(__file__).resolve().parent
    env = dict(os.environ)
    windows = Path(os.environ["SystemRoot"])
    env["PATH"] = os.pathsep.join((str(windows / "System32"), str(windows)))
    workflows = [
        ("--smoke-test", "verify_demo.py", ["Demo-Export.bmp", "Preview.bmp"]),
        ("--smoke-test-v2", "verify_advanced.py", ["Advanced-Export.bmp", "Advanced-Preview.bmp"]),
        ("--smoke-test-v3", "verify_selection.py",
         ["Selection-Export.bmp", "Selection-Crop.bmp", "Selection-Preview.bmp"]),
        ("--smoke-test-v4", "verify_effects.py",
         ["Effects-Export.bmp", "Effects-Crop.bmp", "Effects-Preview.bmp"]),
    ]
    with TemporaryDirectory(prefix="assembly-photo-v4-") as temporary:
        folder = Path(temporary)
        for name in ("AssemblyPhotoEditor.exe", "SDL2.dll"):
            shutil.copy2(args.app / name, folder / name)
        sample = folder / "Mountain-Lake.bmp"
        shutil.copy2(args.sample, sample)
        exe = folder / "AssemblyPhotoEditor.exe"
        for flag, verifier, outputs in workflows:
            subprocess.run([exe, flag, sample.name, *outputs], cwd=folder, env=env,
                           timeout=60, check=True, creationflags=subprocess.CREATE_NO_WINDOW)
            subprocess.run([sys.executable, scripts / verifier, sample, *[folder / n for n in outputs],
                            evidence], check=True)
            for name in outputs[:-1]:
                shutil.copy2(folder / name, evidence / name)
        assert digest(sample) == digest(args.sample), "Source BMP changed"
        assert digest(folder / "Demo-Export.bmp") == "3ac831e87316a87944aa0dd5ee6cae7b541899e87468500faf16391aeb9c78c0"
        assert digest(folder / "Advanced-Export.bmp") == "186afb1978551de7ca74395f0b00329dcdc5dcff9702858bb8642f7cf9cbef73"
        assert digest(folder / "Selection-Export.bmp") == "2df342cdfa0b9653598331c48572fa318e8b40f200706ca8262a119ccb281f5d"
        assert digest(folder / "Selection-Crop.bmp") == "2dc85ac0dd1139dcee02502b3cec7f6644620c7bb2f130476f15ca25f5994bf8"
        print("PASS  All four earlier BMP exports match their v2 and v3 release hashes")
        print("PASS  All four release workflows ran with a Windows system-only PATH")


if __name__ == "__main__":
    main()

