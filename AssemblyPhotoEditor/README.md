# Assembly Photo Editor

RV College of Engineering experiential learning project for Applied Digital Logic Design and Computer Organization (CS234AI).

The app opens a BMP, displays the original beside the working image, applies filters written in x86-64 NASM, and exports a new BMP. C manages the interface and buffers. SDL2 handles BMP input, output and display.

## Run the release

Extract the submission ZIP. Run **AssemblyPhotoEditor.exe** in the app folder and open **Mountain-Lake.bmp** from the same folder. Keep **SDL2.dll** beside the executable. The release targets 64-bit Windows 10 or 11.

1. Click **Open BMP** or press **Ctrl+O**. You can also drop a BMP onto the app.
2. Choose **Grayscale**, **Invert**, **Brightness** or **Contrast**. Use the slider for brightness or contrast, then click **Apply filter**. Each click edits the current working image once.
3. Click **Save BMP** or press **Ctrl+S** and choose a new file. **Reset edits** restores the working image from the original. The app prompts before discarding unsaved edits when you open another image or quit.
4. Use **Tab** and **Shift+Tab** to move focus and **Enter** or **Space** to activate a button. Left and right arrows adjust the selected brightness or contrast value.

## Build from source

Use an x64 MinGW-w64 GCC toolchain and NASM. In the MSYS2 UCRT64 shell, the package names are:

    pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-nasm

From PowerShell in this source folder, with GCC and NASM on PATH:

    powershell -ExecutionPolicy Bypass -File .\setup-sdl.ps1
    powershell -ExecutionPolicy Bypass -File .\build.ps1 -Test

The SDL setup script downloads the official SDL2 2.32.10 MinGW developer archive into the project's local dependency folder. If you already have an x64 SDL2 MinGW SDK, pass its x86_64-w64-mingw32 directory with the build script's **-SdlRoot** parameter. Use **-Gcc** or **-Nasm** to supply the absolute executable paths if those tools are outside PATH.

The build writes the GUI executable, SDL2 runtime, and test executable to **build**. The tests compile the same C and NASM sources used in the GUI.

## Source map

| File | Responsibility |
| --- | --- |
| src/main.c | Windows entry point and Unicode command line |
| src/ui.c | SDL2 desktop interface, native file pickers, preview, and atomic export |
| src/image.c | BMP loading and saving, original and working buffers, and pitch-aware row dispatch |
| src/filters.asm | Windows x64 row loops and arithmetic for all four filters |
| tests/test_editor.c | BMP fixture, filter checks, regression tests, and exhaustive brightness and contrast checks |
| tests/make_demo.py | Generates the included original landscape BMP using Pillow |
| tests/verify_demo.py | Compares the demonstration export against an independent Python reference |

## Filter rules

- **Grayscale** writes the integer average of the three input channels to R, G and B.
- **Invert** returns 255 minus each channel.
- **Brightness** adds a signed offset from -255 to +255 and clamps each channel to 0-255.
- **Contrast** computes 128 + ((channel - 128) × percent) / 100 and clamps the result. The division rounds toward zero. The editor accepts 0-200%, with 100% as the identity.

The editor works with 8-bit RGB channels. SDL2 decodes the file into a canonical RGB24 surface. The app edits a copy, preserves the original pixels, and exports BMP. The release is verified with uncompressed 24-bit BMP files. Save to a regular local folder with a standard-length Windows path.

## Reproduce the release check

From the build folder after compiling and beside SDL2.dll, run the command below from PowerShell. The automated run uses the same renderer, image buffers, filter code and save logic as the desktop app and writes an export and a preview capture. It supplies paths directly, so manual use of the Windows file picker is a separate check.

    $job = Start-Process -FilePath .\AssemblyPhotoEditor.exe -ArgumentList '--smoke-test ..\sample\Mountain-Lake.bmp Exported.bmp Preview.bmp' -Wait -PassThru -WindowStyle Hidden
    $job.ExitCode

An exit code of 0 means the saved file was reopened and every pixel matched the working image. With Python and Pillow installed, run the independent export check from the source folder:

    python .\tests\verify_demo.py .\sample\Mountain-Lake.bmp .\build\Exported.bmp .\build\Preview.bmp .\build\evidence

## Team

| Student | USN |
| --- | --- |
| Sharath Shivaraju | 1RZ25CS165 |
| Poorna Tejas C | RVCE26BCS802 |
| Saketh Kothapalli | 1RZ25CS151 |
| Surya M B | RVCE25BEC096 |
