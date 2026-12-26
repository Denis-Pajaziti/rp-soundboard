<p align="center">
  <img src="img/retro_logo_256.png" alt="Retro Soundboard" width="160">
</p>

<h1 align="center">Retro Soundboard</h1>

<p align="center">
  Soundboard for TeamSpeak 3 with YouTube search, Spotify streaming and a retrowave look.<br>
  <a href="https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest"><b>Download</b></a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="docs/BUILDING.md">Building</a>
</p>

Install it and it is ready to use: no extra tools, no fiddling with push-to-talk settings. It comes with a few sounds,
add your own or play anything straight from YouTube. German and English.

## Features

**Sounds**
- Plays almost any audio or video file (mp3, wav, flac, ogg, mp4, mkv, ...)
- Trim sounds in the waveform, set volume, color, loop and fade in per button (*Edit, trim & loop...*)
- Now playing bar with seeking, loop and a queue (**Shift+click** plays a button after the current sound)
- Quick search (**Ctrl+K**) across all configurations
- Share a whole configuration as one `.rsboard` file

**Music**
- [YouTube](#youtube-integration): search, preview, play and save to buttons
- [Spotify](#spotify): send the music from your Spotify app to the channel

**Comfort**
- [Hotkeys](#hotkeys) for every button and action
- [Audio](#audio): steady volume, sounds get quieter while you talk, level meter with clipping warning
- Updates from inside TeamSpeak

## Installation

**Windows:** close TeamSpeak, download the `.ts3_plugin` file from the
[latest release](https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest) and double-click it. If that doesn't
work, drag the file onto `package_inst.exe` in your TeamSpeak folder.

**Linux:** run this in your TeamSpeak folder, or open the file as a zip and copy the contents of `plugins` to
`~/.ts3client/plugins/`:
```bash
LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH ./package_inst <path-to-download>
```

**Updates:** the soundboard tells you about new releases. It asks first, then closes TeamSpeak and opens the installer.
*Plugins → Retro Soundboard → Check for updates* checks right away.

## Spotify
Needs Windows 10 (2004) or newer and the Spotify desktop app.

- Tick **Spotify** in the header and the music goes to the channel. It pauses and continues with Spotify.
- *Spotify for the others* sets how loud the others hear it, 100 % is about as loud as your voice. What you hear
  yourself is set in Spotify.
- Only Spotify is recorded, no other program.
- Your microphone only opens when you talk, also with push-to-talk.
- The tick is remembered after a restart.

## Audio
The **Audio** section in the soundboard window:

- **Steady volume for listeners** (on by default): since TeamSpeak 3.5.1 every listener's client evens out voice
  volume ("automatic voice volume leveling"). A sound that is quieter than your voice gets turned up more and more on
  their side, and the first words after it come through far too loud. Retro Soundboard sends sounds at about the
  level of your own voice, so there is nothing for their leveling to correct. The *others* volume slider still sets
  the sound relative to your voice.
- **Quieter while I talk**: sounds duck while you speak and come back smoothly
- **Even out loudness of sounds**: every file is measured once in the background, quiet and loud files play at a
  similar level
- **Fade out when stopping** (press stop twice to cut right away)
- **Level meter**: shows how loud voice, sounds and Spotify together go out, with the last 10 seconds and a clipping
  warning. It is grey while TeamSpeak sends nothing.

## YouTube integration
Open it with the **YouTube** button in the soundboard window or via *Plugins → Retro Soundboard → YouTube*.

- **Search** YouTube right inside TeamSpeak (with thumbnails, channel, duration, views) or paste a video / playlist link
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
offers to download the latest release for you (stored in `<TeamSpeak config>/retro_soundboard/bin`). An existing yt-dlp in your
`PATH` or a custom path (YouTube window → Settings) works too.

If downloads suddenly stop working, YouTube changed something - click *Update yt-dlp* in the YouTube settings.
For age restricted videos you can pass extra arguments to yt-dlp, e.g. `--cookies-from-browser firefox`.
Newer yt-dlp versions work best with a JavaScript runtime such as [Deno](https://deno.com) installed (see the yt-dlp documentation).

Downloaded audio is stored in `<TeamSpeak config>/retro_soundboard/youtube`.

## Hotkeys
Click **Hotkeys** in the soundboard header (or *Plugins → Retro Soundboard → Hotkeys*) to see and set all of them in one place: every action plus only the buttons that actually have a sound, with a filter.

They are also in TeamSpeak under *Tools → Options → Hotkeys → Add → Show advanced actions → Plugins → Plugin Hotkey → Retro Soundboard*:

- Press button 1-200, activate sound config 1-4
- Stop all sounds (also cancels YouTube sounds that are still downloading), pause/unpause
- Replay the last sound, play a random sound of the current config
- Next / previous sound config
- Turn button hotkeys on/off (e.g. while typing in a game chat)
- Open the soundboard, open the YouTube search
- Mute myself during playback, mute on my client, volume +/- 20%
- Quick search, loop on/off, ducking on/off, Spotify on/off

## Chat command
`/retro` opens the soundboard, `/retro stop` stops playback, `/retro <button number>` plays a button.

## Language and look
German (default) or English: *Settings → Language*. TeamSpeak's own hotkey list and the plugin menu follow after a
restart. The button in the top right switches between *Retro*, *Dark* and *Light*.

## Coming from RP Soundboard
Retro Soundboard is a separate plugin (`retro_soundboard`) and can be installed next to RP Soundboard.
On first start it takes over your existing `rp_soundboard.ini` (buttons, configurations, settings) once.
Hotkeys have to be set up again because TeamSpeak stores them per plugin.

## Credits and license
Retro Soundboard is based on [RP Soundboard](https://github.com/MGraefe/RP-Soundboard) by Marius Gräfe and is released
under the [MIT license](LICENSE). It uses [FFmpeg](https://ffmpeg.org) (LGPL 2.1) and
[yt-dlp](https://github.com/yt-dlp/yt-dlp).
