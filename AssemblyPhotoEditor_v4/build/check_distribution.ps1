$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$archive = Join-Path (Split-Path -Parent $project) 'Assembly_Photo_Editor_v4_Submission.zip'
$distribution = Join-Path $env:TEMP ('adldel-v4-distribution-' + [Guid]::NewGuid().ToString('N'))
Expand-Archive -LiteralPath $archive -DestinationPath $distribution
$deps = Join-Path $env:TEMP 'adldel_photo_dependencies'

& "$distribution/source/build.ps1" -Nasm "$deps/ucrt64/bin/nasm.exe" -SdlRoot "$deps/SDL2-2.32.10/x86_64-w64-mingw32" -Test |
    Tee-Object "$project/build/distribution-core.txt" | Select-Object -Last 2
if (!$?) { throw 'Extracted source build failed.' }
foreach ($binary in @('app','source/build')) {
    $evidence = Join-Path $distribution ($binary.Replace('/','-') + '-verified')
    python "$distribution/source/tests/check_release.py" "$distribution/$binary" "$distribution/app/Mountain-Lake.bmp" "$evidence"
    if ($LASTEXITCODE) { throw "Packaged workflow failed for $binary" }
    foreach ($file in @('Demo-Export.bmp','Advanced-Export.bmp','Selection-Export.bmp','Selection-Crop.bmp','Effects-Export.bmp','Effects-Crop.bmp')) {
        if ((Get-FileHash "$evidence/$file").Hash -ne (Get-FileHash "$distribution/course/Test-Evidence/$file").Hash) {
            throw "Packaged evidence mismatch for $file"
        }
    }
}
$java = Join-Path $env:TEMP 'adldel-logisim/java21/jdk-21.0.13.1+2-jre/bin/java.exe'
$jar = Join-Path $env:TEMP 'adldel-logisim/logisim-evolution-5.1.0-all.jar'
python "$distribution/logisim/verify_hardware.py" --java $java --jar $jar --output "$distribution/hardware-verified"
if ($LASTEXITCODE) { throw 'Packaged hardware simulation failed.' }
foreach ($file in @('Hardware-Invert.bmp','Hardware-Grayscale.bmp','ImageDemo.circ')) {
    if ((Get-FileHash "$distribution/hardware-verified/$file").Hash -ne (Get-FileHash "$distribution/logisim/evidence/$file").Hash) {
        throw "Hardware evidence mismatch for $file"
    }
}
foreach ($entry in Import-Csv "$project/build/baseline.csv") {
    if ((Get-FileHash -LiteralPath $entry.Path).Hash -ne $entry.Hash) {
        throw "Earlier release changed at $($entry.Path)"
    }
}
Write-Output 'PASS  Extracted source builds and all 85 core checks pass.'
Write-Output 'PASS  Packaged and rebuilt executables reproduce all six included BMP exports.'
Write-Output 'PASS  Packaged Logisim circuits reproduce their vector results and both BMP exports.'
Write-Output 'PASS  All 126 v2 and v3 checksums match.'
Write-Output "Verified distribution at $distribution"
Get-FileHash -LiteralPath $archive | Format-List

