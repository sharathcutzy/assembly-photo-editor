param(
    [string]$SdlRoot = $env:PHOTO_EDITOR_SDL,
    [string]$Nasm = 'nasm',
    [string]$Gcc = 'gcc',
    [switch]$Test
)

$ErrorActionPreference = 'Stop'
$project = $PSScriptRoot
if (!$SdlRoot) { $SdlRoot = Join-Path $project '.deps/SDL2-2.32.10/x86_64-w64-mingw32' }
$SdlRoot = (Resolve-Path -LiteralPath $SdlRoot).Path
$include = Join-Path $SdlRoot 'include/SDL2'
$lib = Join-Path $SdlRoot 'lib'
$dll = Join-Path $SdlRoot 'bin/SDL2.dll'
foreach ($file in @("$include/SDL.h", "$lib/libSDL2.dll.a", $dll)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing SDL2 SDK file $file" }
}
if ((& $Gcc -dumpmachine) -notmatch '^x86_64.*mingw') {
    throw 'Use an x86-64 MinGW-w64 GCC toolchain.'
}

function Invoke-Compiler([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE." }
}

$build = Join-Path $project 'build'
New-Item -ItemType Directory -Path $build -Force | Out-Null
$object = Join-Path $build 'filters.obj'
$exe = Join-Path $build 'AssemblyPhotoEditor.exe'
$testExe = Join-Path $build 'PhotoEditorTests.exe'
Invoke-Compiler $Nasm @('-f', 'win64', "$project/src/filters.asm", '-o', $object)
$flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
    '-DSDL_MAIN_HANDLED', "-I$include", "-I$project/src")
$inputs = @("$project/src/image.c", $object, "-L$lib", '-lSDL2', '-static-libgcc')
Invoke-Compiler $Gcc ($flags + @("$project/src/main.c", "$project/src/ui.c") + $inputs +
    @('-lcomdlg32', '-lgdi32', '-lshell32', '-municode', '-mwindows', '-o', $exe))
Copy-Item -LiteralPath $dll -Destination $build -Force
Write-Host "Built $exe"

if ($Test) {
    Invoke-Compiler $Gcc ($flags + @("$project/tests/test_editor.c") + $inputs + @('-o', $testExe))
    Push-Location $build
    try { Invoke-Compiler $testExe @() }
    finally { Pop-Location }
    $effectsExe = Join-Path $build 'PhotoEffectsTests.exe'
    Invoke-Compiler $Gcc ($flags + @("$project/tests/test_effects.c") + $inputs + @('-o', $effectsExe))
    Push-Location $build
    try { Invoke-Compiler $effectsExe @() }
    finally { Pop-Location }
}
