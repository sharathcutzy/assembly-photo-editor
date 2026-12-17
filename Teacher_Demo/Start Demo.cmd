@echo off
setlocal
cd /d "%~dp0.."
set "v4=%cd%\AssemblyPhotoEditor_v4"
start "" "%cd%\Assembly_Photo_Editor_Block_Diagram.pdf"
start "" "%v4%\submission\Evaluation-Slides.pptx"
start "" "%v4%\build\AssemblyPhotoEditor.exe" "%v4%\sample\Mountain-Lake.bmp"
