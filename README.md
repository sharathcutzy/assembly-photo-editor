# Assembly Photo Editor

A Windows BMP editor for RVCE's Applied Digital Logic Design and Computer Organization project (CS234AI). Version 4 combines eight x86-64 assembly filters, five C effects, three preset looks and rectangular selections. SDL2 loads and saves images. Two Logisim circuits demonstrate the arithmetic behind inversion and grayscale.

![The original lake and a selection after sepia and brightness edits](AssemblyPhotoEditor_v4/submission/evidence/Selection-Preview.png)

## Run the editor

On 64-bit Windows, extract [the v4 submission](Assembly_Photo_Editor_v4_Submission.zip), open the app folder and run **AssemblyPhotoEditor.exe**. Keep SDL2.dll beside the executable. Open Mountain-Lake.bmp, click **Select area**, drag over the lake and apply a filter. Try **Crop selection**, then **Undo** to restore the frame and selection.

In a checkout, [Start Demo](Teacher_Demo/Start%20Demo.cmd) opens the slides, block diagram and editor. See the [demo guide](Teacher_Demo/Demo%20Guide.txt) and [recorded demo](Teacher_Demo/Editor%20replay.gif).

## Source and verification

- [Version 4 build instructions](AssemblyPhotoEditor_v4/README.md) and [assembly routines](AssemblyPhotoEditor_v4/src/filters.asm)
- [Software test results](AssemblyPhotoEditor_v4/submission/evidence/Test-Results.txt) with 85 core checks and image comparisons
- [Logisim setup and circuits](AssemblyPhotoEditor_v4/logisim/README.md) with [4,870 test cases](AssemblyPhotoEditor_v4/logisim/evidence/Logisim-Tests.txt)

The local Java runtime and Logisim JAR are separate dependencies. Follow the Logisim setup above, or place Java 21 and Logisim-evolution 5.1.0 at the paths in [Run Logisim Test](Teacher_Demo/Run%20Logisim%20Test.cmd) for the four-case classroom demo.

## Course materials

[EL poster](Assembly_Photo_Editor_EL_Poster.pdf) · [Abstract](Assembly_Photo_Editor_Abstract.pdf) · [Block diagram](Assembly_Photo_Editor_Block_Diagram.pdf) · [Report](AssemblyPhotoEditor_v4/submission/Project-Report.pdf) · [Evaluation slides](AssemblyPhotoEditor_v4/submission/Evaluation-Slides.pptx)

Earlier versions remain in [v1](AssemblyPhotoEditor/), [v2](AssemblyPhotoEditor_v2/) and [v3](AssemblyPhotoEditor_v3/). Each version has a submission ZIP in the repository root.
