$ErrorActionPreference = 'Stop'
$dependencies = Join-Path $PSScriptRoot '.deps'
$version = '2.32.10'
$archive = Join-Path $dependencies "SDL2-devel-$version-mingw.tar.gz"
$sdk = Join-Path $dependencies "SDL2-$version/x86_64-w64-mingw32"
if (!(Test-Path -LiteralPath "$sdk/bin/SDL2.dll")) {
    New-Item -ItemType Directory -Path $dependencies -Force | Out-Null
    $url = "https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL2-devel-$version-mingw.tar.gz"
    curl.exe --fail --location --silent --show-error --retry 2 --output $archive $url
    if ($LASTEXITCODE -ne 0) { throw 'SDL2 SDK download failed.' }
    tar.exe -xf $archive -C $dependencies
    if ($LASTEXITCODE -ne 0) { throw 'SDL2 SDK extraction failed.' }
}
Write-Host "SDL2 SDK ready at $sdk"
