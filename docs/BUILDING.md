# Building
The GitHub Actions workflow (`.github/workflows/build-plugin.yml`) builds Windows x86/x64 and Linux x64 and packages the
`.ts3_plugin` file. Push a tag like `v2.0.0` to create a release. Local builds need CMake, Qt 5.15, Python and the
FFmpeg submodule (see `ffmpeg/build_ffmpeg.sh`).

## Local development build (Windows 64-bit)
For quick iterations without waiting for GitHub:

1. One-time: install the tools
   ```powershell
   winget install Kitware.CMake
   winget install Python.Python.3.12
   winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
   ```
2. One-time: get the prebuilt FFmpeg libs. Open any GitHub Actions run, download the **ffmpeg-win64** artifact and run
   ```powershell
   .\dev\build-win64.ps1 -FFmpegZip "$env:USERPROFILE\Downloads\ffmpeg-win64.zip"
   ```
   (Qt 5.15.2 is downloaded automatically on the first run. Qt, FFmpeg and the build folder live in
   `%USERPROFILE%\RetroSoundboardDev` - a short path, because Windows build tools break on very long paths.)
   Install a released `.ts3_plugin` once before: the script only copies into the existing plugin folders.
3. Every change afterwards: close TeamSpeak, then
   ```powershell
   .\dev\build-win64.ps1
   ```
   It builds and copies the plugin directly into `%APPDATA%\TS3Client\plugins`.

For a quick CI build of Windows 64-bit only, use *Actions → Build Retro Soundboard → Run workflow* and tick *Quick build*.
