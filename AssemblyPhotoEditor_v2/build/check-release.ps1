param([Parameter(Mandatory)][string]$Python)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$deps = Join-Path $env:TEMP 'adldel_photo_dependencies'
& "$project/build.ps1" -SdlRoot "$deps/SDL2-2.32.10/x86_64-w64-mingw32" -Nasm "$deps/ucrt64/bin/nasm.exe" -Test |
    Tee-Object -FilePath "$project/build/tests.txt"
if (!$?) { exit 1 }

$verify = Join-Path $env:TEMP ('adldel-v2-final-check-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $verify | Out-Null
Copy-Item "$project/build/AssemblyPhotoEditor.exe","$project/build/SDL2.dll","$project/sample/Mountain-Lake.bmp" -Destination $verify
$previousPath = $env:Path
try {
    $env:Path = "$env:WINDIR\System32;$env:WINDIR"
    $basic = Start-Process -FilePath "$verify/AssemblyPhotoEditor.exe" -ArgumentList '--smoke-test Mountain-Lake.bmp Exported.bmp Preview.bmp' -WorkingDirectory $verify -WindowStyle Hidden -Wait -PassThru
    if ($basic.ExitCode) { throw "Basic release workflow failed ($($basic.ExitCode))." }
    $advanced = Start-Process -FilePath "$verify/AssemblyPhotoEditor.exe" -ArgumentList '--smoke-test-v2 Mountain-Lake.bmp Advanced.bmp Advanced-Preview.bmp' -WorkingDirectory $verify -WindowStyle Hidden -Wait -PassThru
    if ($advanced.ExitCode) { throw "Advanced release workflow failed ($($advanced.ExitCode))." }
} finally { $env:Path = $previousPath }
$evidence = "$project/submission/evidence"
& $Python "$project/tests/verify_demo.py" "$verify/Mountain-Lake.bmp" "$verify/Exported.bmp" "$verify/Preview.bmp" $evidence
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $Python "$project/tests/verify_advanced.py" "$verify/Mountain-Lake.bmp" "$verify/Advanced.bmp" "$verify/Advanced-Preview.bmp" $evidence
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Copy-Item "$verify/Exported.bmp" "$evidence/Demo-Export.bmp" -Force
Copy-Item "$verify/Advanced.bmp" "$evidence/Advanced-Export.bmp" -Force
Copy-Item -LiteralPath "$deps/SDL2-2.32.10/LICENSE.txt" -Destination "$project/submission/SDL2-LICENSE.txt" -Force
