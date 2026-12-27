$ErrorActionPreference = 'Stop'

$patcherRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$sourceDir = Join-Path $patcherRoot 'source'
$includeDir = Join-Path $sourceDir 'include'
$outputDir = Join-Path $patcherRoot 'binary'
$buildDir = Join-Path $patcherRoot 'build'

$gxx = 'C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\g++.exe'
$windres = 'C:\Program Files (x86)\Dev-Cpp\MinGW64\bin\windres.exe'
if (-not (Test-Path $gxx)) { throw "g++ not found: $gxx" }
if (-not (Test-Path $windres)) { throw "windres not found: $windres" }

New-Item -ItemType Directory -Force -Path $outputDir, $buildDir | Out-Null

$out = Join-Path $outputDir 'JfglzsPatcher.exe'
$res = Join-Path $buildDir 'app.res'
$rtres = Join-Path $buildDir 'hotkey.res'
$rc = Join-Path $sourceDir 'app.rc'
$hotkeyRc = Join-Path $sourceDir 'hotkey.rc'
$src = @('main.cpp','Core.cpp','Backup.cpp','Patch.cpp','MainWindow.cpp') |
    ForEach-Object { Join-Path $sourceDir $_ }

& $windres $rc -O coff -o $res
if ($LASTEXITCODE -ne 0) { throw "windres failed ($LASTEXITCODE)" }
& $windres $hotkeyRc -O coff -o $rtres
if ($LASTEXITCODE -ne 0) { throw "windres hotkey.rc failed ($LASTEXITCODE)" }

$gppArgs = @(
    '-std=c++17', '-O2', '-Wall', '-Wextra',
    '-municode', '-mwindows', '-static',
    '-static-libgcc', '-static-libstdc++',
    '-I', $includeDir,
    '-o', $out, $res, $rtres
) + $src + @(
    '-ladvapi32', '-lshell32', '-lshlwapi',
    '-lcomctl32', '-lpsapi', '-lcomdlg32'
)

& $gxx @gppArgs
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }

$hash = (Get-FileHash $out -Algorithm SHA256).Hash
Set-Content -Path ($out + '.sha256') -Value $hash -Encoding ASCII
Get-FileHash $out -Algorithm SHA256 | Select-Object Path, Hash
