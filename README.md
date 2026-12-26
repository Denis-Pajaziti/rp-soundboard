# Retro Soundboard
Easy to use soundboard for Teamspeak 3 - with a built-in YouTube integration.

A simple yet powerful soundboard that requires no complicated setup! Just install and it's ready to use. No extra tools, no fiddling with push-to-talk settings etc.
It comes with a set of predefined sounds but of course you can choose your own - or play anything straight from YouTube.

Retro Soundboard is a fork of [RP Soundboard](https://github.com/MGraefe/RP-Soundboard) by Marius Gräfe.

# Features
- Almost any file type (mp3, mp4, wav, flac, ogg, avi, mkv, ...) is supported
- Supports playback of video files (just sound of course, this aint a video player)
- Trim sounds right in the waveform: drag the start and end markers (*Edit, trim & loop...* in the button menu)
- Adjust volume gain for each sound file, loop and fade in per button
- Set keyboard hotkeys for each of your buttons
- **Quick search** (Ctrl+K, the magnifier in the header, or a hotkey): type a few letters, Enter plays, Shift+Enter
  queues - works across all configurations and falls back to a YouTube search
- **Now playing** bar with progress you can click or drag to jump, loop toggle and the queue.
  **Shift+click** a button to play it after the current sound
- **Spotify** (Windows 10 2004 or newer): tick *Spotify* in the header and the music from your Spotify app is sent to
  the channel, at about the level of your voice. It pauses with Spotify, gets quieter while you talk, and your
  microphone only opens when you talk. It has its own volume slider
  for what the others hear. The tick is remembered after a restart.
- **Level meter**: shows how loud voice, sounds and Spotify together go out, with the last 10 seconds and a clipping
  warning
- **Share boards**: *Share board...* saves a configuration as one `.rsboard` file - YouTube sounds as links (your
  friends download them automatically on import), local files optionally included
- **Updates**: the soundboard tells you when a new release is out and installs it: after asking, it
  closes Teamspeak and opens the installer
  (*Plugins → Retro Soundboard → Check for updates* checks right away)

## Audio
The **Audio** section in the soundboard window:

- **Steady volume for listeners** (on by default): since Teamspeak 3.5.1 every listener's client evens out voice
  volume ("automatic voice volume leveling"). A sound that is quieter than your voice gets turned up more and more on
  their side, and the first words after it come through far too loud. Retro Soundboard now sends sounds at about the
  level of your own voice, so there is nothing for their leveling to correct. The *others* volume slider still sets
  the sound relative to your voice.
- **Quieter while I talk**: sounds duck while you speak and come back smoothly
- **Even out loudness of sounds**: every file is measured once in the background, quiet and loud files play at a
  similar level
- **Fade out when stopping** (press stop twice to cut right away)

## Language
German (default) or English: *Settings → Language* in the soundboard window. Windows switch right away; the
descriptions in Teamspeak's own hotkey list and the plugin menu follow after restarting Teamspeak.

## Look
Retro Soundboard comes with a retrowave theme (deep navy, purple - pink - orange sunset gradients, neon button cards).
The button in the top right switches between *Retro*, *Dark* and *Light*.

## Hotkeys
Click **Hotkeys** in the soundboard header (or *Plugins → Retro Soundboard → Hotkeys*) to see and set all of them in one place: every action plus only the buttons that actually have a sound, with a filter.

They are also in Teamspeak under *Tools → Options → Hotkeys → Add → Show advanced actions → Plugins → Plugin Hotkey → Retro Soundboard*:

- Press button 1-200, activate sound config 1-4
- Stop all sounds (also cancels YouTube sounds that are still downloading), pause/unpause
- Replay the last sound, play a random sound of the current config
- Next / previous sound config
- Turn button hotkeys on/off (e.g. while typing in a game chat)
- Open the soundboard, open the YouTube search
- Mute myself during playback, mute on my client, volume +/- 20%
- Quick search, loop on/off, ducking on/off

## YouTube integration
Open it with the **YouTube** button in the soundboard window or via *Plugins → Retro Soundboard → YouTube*.

- **Search** YouTube right inside Teamspeak (with thumbnails, channel, duration, views) or paste a video / playlist link
- **Play directly** into your channel with a double-click - no need to download or save anything by hand
- **Preview** a video only for yourself before you blast it to everyone
- **Save to button**: put a video on the next free button, a specific button, or simply **drag a result onto a button**
- **Drop YouTube links** from your web browser directly onto any button, or use *Paste YouTube link...* in the button menu
- *Choose from YouTube...* in a button's context menu opens the search with that button preselected
- **Recently played** list so you can replay things quickly
- Buttons remember their YouTube link: if the audio file is missing (cache cleared, config copied to another PC) it is downloaded again automatically when you press the button
- All of the usual button features (crop, volume, color, hotkeys) work for YouTube sounds too
- Download cache with "delete unused files" cleanup
- **Fast**: searching talks to YouTube directly (results in about half a second, even while you type), the selected
  result is downloaded in the background so *Play* / *Preview* start right away, and on Windows the quick-starting
  unpacked yt-dlp build is used

The YouTube features use [yt-dlp](https://github.com/yt-dlp/yt-dlp). You don't have to install it yourself: the YouTube window
offers to download the latest release for you (stored in `<Teamspeak config>/retro_soundboard/bin`). An existing yt-dlp in your
`PATH` or a custom path (YouTube window → Settings) works too.

If downloads suddenly stop working, YouTube changed something - click *Update yt-dlp* in the YouTube settings.
For age restricted videos you can pass extra arguments to yt-dlp, e.g. `--cookies-from-browser firefox`.
Newer yt-dlp versions work best with a JavaScript runtime such as [Deno](https://deno.com) installed (see the yt-dlp documentation).

Downloaded audio is stored in `<Teamspeak config>/retro_soundboard/youtube`.

## Chat command
`/retro` opens the soundboard, `/retro stop` stops playback, `/retro <button number>` plays a button.

## Coming from RP Soundboard
Retro Soundboard is a separate plugin (`retro_soundboard`) and can be installed next to RP Soundboard.
On first start it takes over your existing `rp_soundboard.ini` (buttons, configurations, settings) once.
Hotkeys have to be set up again because Teamspeak stores them per plugin.

# Installation
## On Windows
* Simply double-click the downloaded ts3_plugin file and follow the instructions.
* If double-clicking doesn't work, you can also drag&drop the plugin file onto `package_inst.exe` in your Teamspeak installation folder
## On Linux
* Use the `package_inst` executable from your Teamspeak installation. From within the Teamspeak installation folder execute:
  ```bash
  LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH ./package_inst <path-to-download>
  ```
* alternatively you can open the download with any archive manager (it's just a renamed zip file) and extract the contents of the `plugins` folder to `~/.ts3client/plugins/`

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
