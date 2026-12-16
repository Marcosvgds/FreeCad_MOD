# SPDX-License-Identifier: LGPL-2.1-or-later
# Build and install Lucent UI on Windows, without installing anything system-wide
# (besides the compiler, which must already be there).
#
#   powershell -ExecutionPolicy Bypass -File tools\build_windows.ps1
#   powershell -ExecutionPolicy Bypass -File tools\build_windows.ps1 -NoInstall
#
# Needs: Visual Studio 2022 or its "Build Tools", with the "Desktop development with C++"
# workload. Downloads micromamba and conda-forge's Qt into .lucent-build\ inside the
# repository; delete that folder to clean up.
param([switch]$NoInstall, [string]$QtVersion = "6.5.3")
$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$Work = Join-Path $Root ".lucent-build"
New-Item -ItemType Directory -Force -Path $Work | Out-Null

# --- compiler ---------------------------------------------------------------------------
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "Visual Studio (or Build Tools) with C++ not found." }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Visual Studio found, but without the C++ tools (Desktop development with C++)." }
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"
Write-Host "==> using MSVC from $vs"
# Prefer the VS 2019 toolset (14.29): newer toolsets produce binaries that need an equally
# new C++ runtime, which FreeCAD may not ship. Install it in the Visual Studio Installer
# ("MSVC v142 - VS 2019 C++ x64/x86 build tools") if missing.
$toolsetArg = ""
if (Test-Path (Join-Path $vs "VC\Tools\MSVC\14.29*")) { $toolsetArg = "-vcvars_ver=14.29" }
else { Write-Warning "MSVC v142 (14.29) toolset not found; using the default one. The plugin may then need the latest Visual C++ runtime." }
cmd /c "`"$vcvars`" $toolsetArg >nul && set" | ForEach-Object {
    if ($_ -match "^(.*?)=(.*)$") { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
}

# --- micromamba + Qt ------------------------------------------------------------------------
$mm = Join-Path $Work "Library\bin\micromamba.exe"
if (-not (Test-Path $mm)) {
    Write-Host "==> downloading micromamba"
    $archive = Join-Path $Work "micromamba.tar.bz2"
    Invoke-WebRequest "https://micro.mamba.pm/api/micromamba/win-64/latest" -OutFile $archive
    tar -xjf $archive -C $Work Library/bin/micromamba.exe
}
$envDir = Join-Path $Work "env"
$env:MAMBA_ROOT_PREFIX = Join-Path $Work "root"
if (-not (Test-Path $envDir)) {
    Write-Host "==> creating build environment (Qt $QtVersion from conda-forge)"
    & $mm create -y -q -p $envDir -c conda-forge "qt6-main=$QtVersion" cmake ninja python
    if ($LASTEXITCODE) { throw "micromamba failed" }
}
$lib = Join-Path $envDir "Library"
$env:PATH = "$envDir;$envDir\Scripts;$lib\bin;$env:PATH"

# --- build -----------------------------------------------------------------------------------
Write-Host "==> building"
$build = Join-Path $Work "build"
cmake -S $Root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$lib"
if ($LASTEXITCODE) { throw "cmake configure failed" }
cmake --build $build
if ($LASTEXITCODE) { throw "build failed" }

Write-Host "==> quick check: load the plugin and render the widget gallery"
$env:QT_QPA_PLATFORM = "offscreen"
$env:QT_PLUGIN_PATH = Join-Path $build "plugins"
& (Join-Path $build "tools\gallery\lucent_gallery.exe") --factory --shot (Join-Path $Work "gallery.png")
Remove-Item env:QT_QPA_PLATFORM, env:QT_PLUGIN_PATH
Write-Host "    gallery screenshot: $Work\gallery.png"

$dist = Join-Path $Work "dist"
python (Join-Path $Root "tools\stage_addon.py") --build $build --out $dist --tag win32-AMD64
if ($LASTEXITCODE) { throw "staging failed" }

if ($NoInstall) { Write-Host "Addon staged in $dist\LucentUI"; exit 0 }

# --- install (same folders as the .exe installer) ----------------------------------------------
$base = Join-Path $env:APPDATA "FreeCAD"
if (-not (Test-Path $base)) { throw "No FreeCAD settings folder ($base). Start FreeCAD once, close it, run this again." }
$targets = @(Join-Path $base "Mod")
Get-ChildItem -Path $base -Directory -Filter "v*" | ForEach-Object { $targets += (Join-Path $_.FullName "Mod") }
foreach ($mod in $targets) {
    New-Item -ItemType Directory -Force -Path $mod | Out-Null
    $dest = Join-Path $mod "LucentUI"
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Copy-Item -Recurse (Join-Path $dist "LucentUI") $dest
    Write-Host "installed $dest"
}
Write-Host "`nDone. Start FreeCAD (close it first if it is open). Icons appear after a second start."
