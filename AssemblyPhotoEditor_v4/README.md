# Assembly Photo Editor, version 4

RV College of Engineering experiential learning project for Applied Digital Logic Design and Computer Organization (CS234AI).

The app opens a BMP, compares the original with a working image, and exports a new BMP. Eight colour and tone filters run in x86-64 NASM. C manages image transforms, edit history, and the interface. SDL2 handles BMP input, output and display.

## Run the release

Extract the submission ZIP. Run **AssemblyPhotoEditor.exe** in the app folder and open **Mountain-Lake.bmp** from the same folder. Keep **SDL2.dll** beside the executable. The release targets 64-bit Windows 10 or 11.

1. Click **Open BMP** or press **Ctrl+O**. You can also drop a BMP onto the app.
2. In **Filters**, select an effect, adjust its slider if present, and click **Apply filter**. Each click edits the working image once.
3. In **Transform**, rotate 90° in either direction, flip horizontally or vertically, crop to a centered percentage, or resize by percentage. Click **Apply transform** to commit the change.
4. Use **Undo** and **Redo** or **Ctrl+Z** and **Ctrl+Y**. **Reset edits** restores the original pixels and dimensions and can itself be undone. A new edit after Undo replaces the redo branch.
5. In **View**, switch between side-by-side and a comparison wipe. Drag across the wipe to move its divider. When zoomed in, drag either side-by-side preview or use the middle mouse button in wipe view to pan. Scroll to zoom and use **Fit** or **Ctrl+0** to recenter. Hover over an image pixel to read coordinates and RGB. The histogram shows the distribution of average RGB intensity in the edited image.
6. Click **Save BMP** or press **Ctrl+S** and choose a new file. The app prompts before discarding unsaved changes when you open another image or quit.
7. Use **Tab** and **Shift+Tab** to move focus and **Enter** or **Space** to activate a button. Left and right arrows adjust the selected slider.

## Effects and looks

Open **Effects** for Blur, Sharpen, Edge detection, Emboss and Auto contrast. Open **Looks** for Vintage, Monochrome and Vivid. Click the tool name and **Apply effect** or **Apply look**. Each operation respects the active rectangle and adds one undo step.

Blur averages a 3 × 3 neighborhood. Sharpen uses five times the center minus the four adjacent pixels. Edge detection takes the absolute four-neighbor Laplacian. Emboss subtracts the upper-left pixel from the lower-right pixel and adds 128. These C effects read the complete image before the operation, including neighboring pixels outside a selection. At the image edges, sampling repeats the nearest valid pixel. RGB values clip to 0–255.

Auto contrast stretches each selected channel from its minimum and maximum to 0–255. A channel with a constant value keeps that value. The NASM based looks combine sepia and 110% contrast for Vintage, mean grayscale and 125% contrast for Monochrome, or 140% saturation and 110% contrast for Vivid.

The interface needs at least a 960 × 700 window. Its tabs follow the same order for keyboard and mouse use. If a replacement preview texture cannot be allocated, the editor keeps the preceding preview available while reporting the failure.

## Selective editing

Click **Select area** and drag across the edited image in either direction. The editor opens the side-by-side view for selection. The outline marks the exact image region under the drag, including both endpoint pixels. A single click selects one pixel. Press **Esc** to cancel drawing.

Each of the eight filters now applies inside the active rectangle. Stack filters on the same rectangle, use **Crop selection** to keep those pixels, or use **Clear selection** to return to whole-image filtering. Saving exports the working pixels without the outline. Choosing a selection does not mark the file modified or add a history step.

A crop, reset or geometry transform clears the active rectangle on the resulting frame. Undo restores the previous frame with its selection. Opening another BMP starts a fresh session.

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
| src/image.c | BMP loading and saving, pitch-aware row dispatch, transforms, and bounded image history |
| src/filters.asm | Windows x64 row loops and arithmetic for all eight filters |
| tests/test_editor.c | BMP fixture, filter checks, regression tests, and exhaustive brightness and contrast checks |
| tests/make_demo.py | Generates the included original landscape BMP using Pillow |
| tests/verify_demo.py | Compares the demonstration export against an independent Python reference |
| tests/verify_advanced.py | Checks the sepia, saturation, horizontal flip and resize workflow against Pillow |

## Filter rules

- **Grayscale** writes the integer average of the three input channels to R, G and B.
- **Invert** returns 255 minus each channel.
- **Brightness** adds a signed offset from -255 to +255 and clamps each channel to 0-255.
- **Contrast** computes 128 + ((channel - 128) × percent) / 100 and clamps the result. The division rounds toward zero. The editor accepts 0-200%, with 100% as the identity.
- **Sepia** uses a 3 × 3 RGB coefficient matrix with integer scale 1,000 and clips each output to 255.
- **Threshold** makes a pixel white when its mean channel intensity meets or exceeds the cutoff. All other pixels become black.
- **Saturation** scales each channel's distance from the original pixel's RGB mean. A factor of 0% gives mean grayscale and 100% preserves the original colour.
- **Posterize** keeps 1-8 high bits per channel and spreads the discrete values across the full 0-255 range.

Transforms use destination-to-source coordinates. Resize uses nearest-neighbour sampling. Preview zoom and pan affect display only. History retains the current frame and up to 16 earlier states, trims older snapshots toward a 128 MiB budget, and retains the latest undo even for an exceptionally large image.

The editor works with 8-bit RGB channels. SDL2 decodes the file into a canonical RGB24 surface. The app edits a copy, preserves the original pixels, and exports BMP. The release is verified with uncompressed 24-bit BMP files. Save to a regular local folder with a standard-length Windows path.

## Reproduce the release check

From the build folder after compiling and beside SDL2.dll, run the command below from PowerShell. The automated run uses the same renderer, image buffers, filter code and save logic as the desktop app and writes an export and a preview capture. It supplies paths directly, so manual use of the Windows file picker is a separate check.

    $job = Start-Process -FilePath .\AssemblyPhotoEditor.exe -ArgumentList '--smoke-test ..\sample\Mountain-Lake.bmp Exported.bmp Preview.bmp' -Wait -PassThru -WindowStyle Hidden
    $job.ExitCode

An exit code of 0 means the saved file was reopened and every pixel matched the working image. With Python and Pillow installed, run the independent export check from the source folder:

    python .\tests\verify_demo.py .\sample\Mountain-Lake.bmp .\build\Exported.bmp .\build\Preview.bmp .\build\evidence

From the build folder, the advanced workflow exercises four chained edits, undo and redo across a dimension change, and the comparison controls:

    $job = Start-Process -FilePath .\AssemblyPhotoEditor.exe -ArgumentList '--smoke-test-v2 ..\sample\Mountain-Lake.bmp Advanced.bmp Advanced-Preview.bmp' -Wait -PassThru -WindowStyle Hidden
    $job.ExitCode

Run the independent advanced comparison from the source folder:

    python .\tests\verify_advanced.py .\sample\Mountain-Lake.bmp .\build\Advanced.bmp .\build\Advanced-Preview.bmp .\build\evidence

## Run all four packaged workflows

With Python and Pillow installed, run this from the source directory after building:

    python tests/check_release.py build sample/Mountain-Lake.bmp build/evidence

You can also point the script at the extracted app folder. It runs the same executable with a Windows system-only PATH, compares both legacy BMP hashes, and checks the selective full-image and cropped exports pixel by pixel. The v3 workflow exercises dragging while zoomed and panned, comparison, region filtering, cropping, undo, redo and original-file protection.

## Logisim hardware companion

The **logisim** folder in the release contains an actual pixel-processing circuit and a ROM-driven image demo for Logisim-evolution. The arithmetic circuit implements RGB inversion and mean grayscale. The accompanying Python script prepares the ROM from a small BMP and reconstructs BMPs from the simulator output. Read logisim/README.md for the tested version, Java requirement and reproduction commands.

The Windows application continues to use C, NASM and SDL2. The circuit provides a second course demonstration of the same pixel arithmetic using logic components.

## Team

| Student | USN |
| --- | --- |
| Sharath Shivaraju | 1RZ25CS165 |
| Poorna Tejas C | RVCE26BCS802 |
| Saketh Kothapalli | 1RZ25CS151 |
| Surya M B | RVCE25BEC096 |
