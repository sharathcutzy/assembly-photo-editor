@echo off
setlocal
cd /d "%~dp0.."
set "run=%cd%\build\teacher-demo"
set "v4=%cd%\AssemblyPhotoEditor_v4"
echo Assembly Photo Editor - Logisim pixel test
echo.
echo    Input RGB         Inverted RGB         Gray
echo    90 150 60         165 105 195          100
echo   255 255 255          0   0   0          255
echo     0   1   1        255 254 254            0
echo   255   0   0          0 255 255           85
echo.
"%run%\jdk-21.0.13.1+2-jre\bin\java.exe" -jar "%run%\logisim.jar" --no-splash --test-vector PixelCore "%v4%\build\demo\Logisim-Demo-Vectors.txt" "%v4%\logisim\PixelCore.circ"
echo.
if /i "%~1"=="check" exit /b %errorlevel%
pause
