<#
.SYNOPSIS
  Local Windows 64-bit development build of Retro Soundboard.

.DESCRIPTION
  Builds the plugin and copies it straight into your TeamSpeak 3 plugin folder,
  so testing a change is: run this script, start TeamSpeak.

  One-time requirements (see README "Local development build"):
    - Visual Studio 2022 Build Tools with "Desktop development with C++"
    - CMake, Python 3, git
    - FFmpeg libs in ffmpeg\build\x86_64 (download the "ffmpeg-win64" artifact
      of any GitHub Actions run, or use -FFmpegZip)
  Qt 5.15.2 (msvc2019_64) is downloaded automatically into .deps\ on first run.

.PARAMETER FFmpegZip
  Path to the downloaded "ffmpeg-win64" artifact zip; it is extracted to ffmpeg\build\x86_64.

.PARAMETER Clean
  Delete the build directory first.

.PARAMETER NoInstall
  Only build, don't copy into the TeamSpeak plugin folder.

.PARAMETER Config
  Release (default) or Debug.
#>
param(
	[string]$FFmpegZip,
	[switch]$Clean,
	[switch]$NoInstall,
	[ValidateSet('Release', 'Debug', 'RelWithDebInfo')][string]$Config = 'Release'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$deps = Join-Path $root '.deps'
$buildDir = Join-Path $root 'build64'
$ffmpegDir = Join-Path $root 'ffmpeg\build\x86_64'
$qtDir = Join-Path $deps 'Qt\5.15.2\msvc2019_64'

function Step($text) { Write-Host "`n==> $text" -ForegroundColor Cyan }

# ---------------------------------------------------------------- tools
Step 'Checking tools'
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake -and (Test-Path "$env:ProgramFiles\CMake\bin\cmake.exe")) { $cmake = "$env:ProgramFiles\CMake\bin\cmake.exe" }
if (-not $cmake) { throw 'CMake not found. Install it with: winget install Kitware.CMake' }

$python = $null
foreach ($candidate in @(
		"$env:LOCALAPPDATA\Programs\Python\Python313\python.exe",
		"$env:LOCALAPPDATA\Programs\Python\Python312\python.exe",
		"$env:LOCALAPPDATA\Programs\Python\Python311\python.exe")) {
	if (Test-Path $candidate) { $python = $candidate; break }
}
if (-not $python) {
	$cmd = Get-Command python -ErrorAction SilentlyContinue
	if ($cmd -and $cmd.Source -notlike '*WindowsApps*') { $python = $cmd.Source }
}
if (-not $python) { throw 'Python 3 not found. Install it with: winget install Python.Python.3.12' }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere) -or -not (& $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath)) {
	throw 'Visual Studio C++ build tools not found. Install with: winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"'
}
Write-Host "cmake : $cmake"
Write-Host "python: $python"

# ---------------------------------------------------------------- FFmpeg
if ($FFmpegZip) {
	Step "Extracting FFmpeg libs from $FFmpegZip"
	if (Test-Path $ffmpegDir) { Remove-Item -Recurse -Force $ffmpegDir }
	New-Item -ItemType Directory -Force $ffmpegDir | Out-Null
	Expand-Archive -Path $FFmpegZip -DestinationPath $ffmpegDir -Force
}
if (-not (Test-Path (Join-Path $ffmpegDir 'include\libavcodec\avcodec.h'))) {
	throw @"
FFmpeg libs missing in $ffmpegDir.
Download the 'ffmpeg-win64' artifact from a GitHub Actions run (Actions -> run -> Artifacts)
and run:  .\dev\build-win64.ps1 -FFmpegZip <path to ffmpeg-win64.zip>
"@
}

# ---------------------------------------------------------------- Qt
if (-not (Test-Path (Join-Path $qtDir 'lib\cmake\Qt5\Qt5Config.cmake'))) {
	Step 'Downloading Qt 5.15.2 (msvc2019_64) - only needed once'
	$venv = Join-Path $deps 'aqt-venv'
	if (-not (Test-Path "$venv\Scripts\python.exe")) { & $python -m venv $venv }
	& "$venv\Scripts\python.exe" -m pip install --quiet 'aqtinstall>=3.1,<4'
	& "$venv\Scripts\python.exe" -m aqt install-qt windows desktop 5.15.2 win64_msvc2019_64 -O (Join-Path $deps 'Qt')
	if ($LASTEXITCODE -ne 0) { throw 'Qt download failed' }
}

# ---------------------------------------------------------------- configure + build
if ($Clean -and (Test-Path $buildDir)) {
	Step 'Cleaning build directory'
	Remove-Item -Recurse -Force $buildDir
}

if (-not (Test-Path (Join-Path $buildDir 'CMakeCache.txt'))) {
	Step 'Configuring'
	# _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR: TeamSpeak may load an older msvcp140.dll than the one
	# matching the VS 2022 toolset; without this std::mutex can crash in that situation.
	& $cmake -S $root -B $buildDir -G 'Visual Studio 17 2022' -A x64 `
		"-DCMAKE_PREFIX_PATH=$qtDir" `
		"-DPython_EXECUTABLE=$python" `
		'-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /GR /EHsc /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR' `
		'-DRPSB_MAKE_PLUGIN_FILE=OFF'
	if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
}

Step "Building ($Config)"
& $cmake --build $buildDir --config $Config -- /m /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }

$dll = Get-ChildItem -Path $buildDir -Recurse -Filter 'retro_soundboard_win64.dll' |
	Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $dll) { throw 'Build succeeded but retro_soundboard_win64.dll was not found' }
Write-Host "Built: $($dll.FullName)" -ForegroundColor Green

# ---------------------------------------------------------------- install into TeamSpeak
if ($NoInstall) { return }

$pluginDir = Join-Path $env:APPDATA 'TS3Client\plugins'
if (-not (Test-Path (Split-Path $pluginDir))) {
	Write-Warning "TeamSpeak config folder not found ($pluginDir). Copy the DLL manually."
	return
}

if (Get-Process -Name 'ts3client_win64', 'ts3client_win32' -ErrorAction SilentlyContinue) {
	Write-Warning 'TeamSpeak is running - close it, then run this script again (the DLL is locked while TeamSpeak runs).'
	return
}

Step "Installing into $pluginDir"
New-Item -ItemType Directory -Force $pluginDir | Out-Null
Copy-Item $dll.FullName -Destination $pluginDir -Force
$assets = Join-Path $root 'deploy\plugins\retro_soundboard'
$assetTarget = Join-Path $pluginDir 'retro_soundboard'
New-Item -ItemType Directory -Force $assetTarget | Out-Null
Copy-Item (Join-Path $assets '*') -Destination $assetTarget -Recurse -Force

Write-Host "`nDone. Start TeamSpeak and enable 'Retro Soundboard' under Tools > Options > Addons if needed." -ForegroundColor Green
