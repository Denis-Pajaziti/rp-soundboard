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

## ✨ What's new compared to RP Soundboard

[Spotify](#-spotify-in-your-channel) · [YouTube](#-youtube-built-in) · [Share boards](#-share-boards) ·
[Hotkeys](#-hotkeys-in-one-place) · [Quick search](#-quick-search) · [Player](#-player-with-a-queue) ·
[Volume](#-volume-that-fits) · [Level meter](#-level-meter) · [Updates](#-one-click-updates) ·
[Look](#-retro-look-german-and-english)

### 🎧 Spotify in your channel
- Tick **Spotify** and everybody hears the music from your Spotify app
- A separate slider for how loud the others hear it
- Gets quieter while you talk or while a sound plays
- Your microphone only opens when you talk

[More about Spotify](#spotify)

### 📺 YouTube built in
- Search right inside TeamSpeak, with results while you type
- Double-click plays to the channel right away, *Preview* plays only for you
- Drag videos onto buttons or drop links from your browser
- Playlist links work too, and there is a list of recently played videos

[More about YouTube](#youtube)

### 📦 Share boards
- *Share board...* saves a whole configuration as one `.rsboard` file you can send to friends
- *Import board...* loads it into the active configuration
- YouTube sounds are shared as links and download by themselves on your friends' side
- You can include your own sound files

### 🎹 Hotkeys in one place
- A window with all actions and only the buttons that have a sound, instead of the long list in TeamSpeak
- Set the key right there, with a filter to find things quickly
- Many new hotkeys: last sound, random sound, next / previous configuration, loop, Spotify, quick search, YouTube search
  and more
- Switch button hotkeys off with a key, e.g. while typing in a game chat

<p align="center">
  <img src="docs/images/hotkeys-en.png" alt="Hotkeys window" width="480">
</p>

[All hotkeys](#hotkeys)

### 🔍 Quick search
- **Ctrl+K** or your own hotkey, even while you are in a game
- Type a few letters, Enter plays, **Shift+Enter** adds to the queue
- Searches all configurations. Nothing found? Continue on YouTube.

<p align="center">
  <img src="docs/images/search-en.png" alt="Quick search" width="480">
</p>

### 🎵 Player with a queue
- Shows what is playing and what comes next, and lets you jump within the sound
- **Shift+click** on a button plays it after the current sound
- Loop the current sound or set it per button, plus fade in per button
- Trim start and end right in the waveform

<p align="center">
  <img src="docs/images/player-en.png" alt="Now playing bar and trimming in the waveform" width="640">
</p>

### 🔊 Volume that fits
- **Steady:** sounds no longer get louder and louder for your listeners
- **Quieter while I talk:** sounds make room for your voice
- **Even loudness:** quiet and loud files play at a similar level
- **Fade out** when stopping instead of cutting off

[More about audio](#audio)

### 📊 Level meter
Shows how loud voice, sounds and Spotify together go out: with the last 10 seconds and a warning before it clips.

<p align="center">
  <img src="docs/images/spotify-meter-en.png" alt="Spotify slider and level meter" width="600">
</p>

### 🔄 One-click updates
The soundboard tells you about new versions and shows what's new. If you want, it closes TeamSpeak and opens the
installer.

### 🌴 Retro look, German and English
- Retrowave theme with neon buttons, *Dark* and *Light* are still there
- Everything in German and English, switch at any time

The [changelog](CHANGELOG.md) lists what came with which version.

## And the classics
- Plays almost any audio or video file (mp3, wav, flac, ogg, mp4, mkv, ...)
- Volume, color, trimming and hotkey per button
- Up to 4 configurations with their own buttons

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
