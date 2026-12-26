<p align="center">
  <img src="img/retro_logo_256.png" alt="Retro Soundboard" width="160">
</p>

<h1 align="center">Retro Soundboard</h1>

<p align="center">
  <a href="README.md">Deutsch</a> · <b>English</b>
</p>

<p align="center">
  Soundboard for TeamSpeak 3 with YouTube search, Spotify streaming and a retrowave look.<br>
  <a href="https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest"><b>Download</b></a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="docs/BUILDING.md">Building</a>
</p>

Install it and it is ready to use: no extra tools, no fiddling with push-to-talk settings. It comes with a few sounds,
add your own or play them straight from YouTube.

## ✨ What's new

### 🎧 Spotify in your channel
Tick **Spotify** and everybody hears the music from your Spotify app. A separate slider sets how loud it is for the
others. Your microphone only opens when you talk. [More](#spotify)

### 📊 Level meter
Shows how loud voice, sounds and Spotify together go out, with the last 10 seconds and a warning before it clips.

<p align="center">
  <img src="docs/images/spotify-meter-en.png" alt="Spotify slider and level meter" width="600">
</p>

### 🔊 Steady volume
Sounds no longer get louder and louder for your listeners. If you like, they get quieter while you talk.
[More](#audio)

### 🎵 Player with a queue
Jump within the current sound, loop it and queue others: **Shift+click** plays a button after the current sound. Trim
start and end right in the waveform.

<p align="center">
  <img src="docs/images/player-en.png" alt="Now playing bar and trimming in the waveform" width="720">
</p>

### Also new
| | |
|---|---|
| 🔍 **Quick search** | **Ctrl+K**, type a few letters, Enter: finds sounds in all configurations |
| ⌨️ **Hotkeys window** | see and set all hotkeys in one place |
| 📦 **Share boards** | send a whole configuration to friends as one `.rsboard` file |
| 🔄 **Updates** | install new versions from inside TeamSpeak |
| 🌍 **German and English** | switch at any time |

The [changelog](CHANGELOG.md) lists what came with which version.

## All features
- Plays almost any audio or video file (mp3, wav, flac, ogg, mp4, mkv, ...)
- [YouTube](#youtube): search, preview, play and save to buttons
- Volume, color, trimming, loop, fade in and hotkey per button
- Three themes: *Retro*, *Dark* and *Light*

## Installation

**Windows:** close TeamSpeak, download the `.ts3_plugin` file from the
[latest release](https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest) and double-click it. If that doesn't
work, drag the file onto `package_inst.exe` in your TeamSpeak folder.

**Linux:** run this in your TeamSpeak folder, or open the file as a zip and copy the contents of `plugins` to
`~/.ts3client/plugins/`:
```bash
LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH ./package_inst <path-to-file>
```

**Updates:** the soundboard tells you about new versions. It asks first, then closes TeamSpeak and opens the installer.
To check right away: *Plugins → Retro Soundboard → Check for updates*.

## Spotify
Needs Windows 10 (2004) or newer and the Spotify desktop app.

- Tick **Spotify** at the top of the window. When you pause Spotify, the stream pauses too.
- *Spotify for the others* sets how loud the others hear it. 100 % is about as loud as your voice. What you hear
  yourself is set in Spotify.
- Only Spotify is recorded, no other program.
- Your microphone only opens when you talk, also with push-to-talk.
- The tick is remembered after a restart.

## Audio
In the **Audio** section of the soundboard window:

- **Steady volume for listeners** (on by default): since TeamSpeak 3.5.1 the listeners' TeamSpeak evens out every voice
  automatically. A quiet sound gets louder and louder there, and your next words come through far too loud. That is why
  Retro Soundboard sends sounds at about the level of your voice.
- **Quieter while I talk**: sounds get quieter while you speak and come back smoothly
- **Even out loudness of sounds**: quiet and loud files play at a similar level
- **Fade out when stopping**: press stop twice to cut right away

The **level meter** is grey while TeamSpeak sends nothing.

## YouTube
Open it with the **YouTube** button or via *Plugins → Retro Soundboard → YouTube*.

- **Search** right inside TeamSpeak, or paste a video or playlist link
- **Double-click** plays a result to the channel right away, *Preview* plays it only for you
- **Drag it onto a button** to save it there. Links from your browser can be dropped the same way.
- **Recently played** remembers what was on
- If the audio file of a button is missing, it is downloaded again when you press the button

This needs [yt-dlp](https://github.com/yt-dlp/yt-dlp). The YouTube window offers to download it. An existing yt-dlp in
your `PATH` or a custom path works too.

**Downloads suddenly stop working?** Then YouTube changed something: click *Update yt-dlp* in the YouTube settings.
Newer yt-dlp versions work best with [Deno](https://deno.com) installed. For age-restricted videos you can pass your own
arguments to yt-dlp, e.g. `--cookies-from-browser firefox`.

The files are in the TeamSpeak config folder under `retro_soundboard/youtube`, yt-dlp is under `retro_soundboard/bin`.

## Hotkeys
Click **Hotkeys** at the top of the window to see all actions and all buttons that have a sound:

- Press button 1-200, activate configuration 1-4, next / previous configuration
- Stop all sounds, pause / continue
- Replay the last sound, play a random sound, loop on/off
- Volume +/- 20 %, mute on my client, mute myself during playback
- Ducking (quieter while talking) on/off, Spotify on/off
- Open the soundboard, the YouTube search or the quick search
- Button hotkeys on/off, e.g. while typing in a game chat

To remove a hotkey, use *Tools → Options → Hotkeys* in TeamSpeak.

## Chat commands
| Command | What it does |
|---|---|
| `/retro` | opens the soundboard |
| `/retro stop` | stops playback |
| `/retro 5` | presses button 5 |

## Language
German is the default, English is under *Einstellungen → Sprache* (Settings → Language). TeamSpeak's own hotkey list and
the plugin menu follow after a restart.

## Coming from RP Soundboard
Retro Soundboard is a separate plugin and runs next to RP Soundboard. On first start it takes over your buttons,
configurations and settings once. Only hotkeys have to be set again, because TeamSpeak stores them per plugin.

## Credits and license
Retro Soundboard is based on [RP Soundboard](https://github.com/MGraefe/RP-Soundboard) by Marius Gräfe and is released
under the [MIT license](LICENSE). It uses [FFmpeg](https://ffmpeg.org) (LGPL 2.1) and
[yt-dlp](https://github.com/yt-dlp/yt-dlp).
