<p align="center">
  <img src="img/retro_logo_256.png" alt="Retro Soundboard" width="160">
</p>

<h1 align="center">Retro Soundboard</h1>

<p align="center">
  <b>Deutsch</b> · <a href="README.en.md">English</a>
</p>

<p align="center">
  Soundboard für TeamSpeak 3 mit YouTube-Suche, Spotify-Übertragung und Retrowave-Look.<br>
  <a href="https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest"><b>Download</b></a> ·
  <a href="CHANGELOG.md">Änderungen</a> ·
  <a href="docs/BUILDING.md">Selbst bauen</a>
</p>

Installieren und loslegen: keine Zusatzprogramme, kein Gefummel an den Push-to-Talk-Einstellungen. Ein paar Sounds sind
dabei, eigene kannst du hinzufügen oder direkt von YouTube abspielen.

## ✨ Das ist neu gegenüber RP Soundboard

[Spotify](#-spotify-in-den-channel) · [YouTube](#-youtube-eingebaut) · [Boards teilen](#-boards-teilen) ·
[Hotkeys](#-hotkeys-an-einem-ort) · [Schnellsuche](#-schnellsuche) · [Player](#-player-mit-warteschlange) ·
[Lautstärke](#-lautstärke-die-passt) · [Pegelanzeige](#-pegelanzeige) · [Updates](#-updates-mit-einem-klick) ·
[Look](#-retro-look-deutsch-und-englisch)

### 🎧 Spotify in den Channel
- Haken bei **Spotify** setzen, und alle hören die Musik aus deiner Spotify-App
- Eigener Regler dafür, wie laut die anderen sie hören
- Wird leiser, während du redest oder ein Sound läuft
- Dein Mikrofon geht nur auf, wenn du sprichst

[Mehr zu Spotify](#spotify)

### 📺 YouTube eingebaut
- Direkt in TeamSpeak suchen, Ergebnisse kommen schon beim Tippen
- Doppelklick spielt sofort in den Channel, *Vorhören* nur für dich
- Videos auf Buttons ziehen oder Links aus dem Browser ablegen
- Auch Playlist-Links, dazu eine Liste mit zuletzt gespielten Videos

[Mehr zu YouTube](#youtube)

### 📦 Boards teilen
- *Board teilen...* speichert eine ganze Konfiguration als eine `.rsboard`-Datei, die du Freunden schicken kannst
- *Board importieren...* lädt sie in die aktive Konfiguration
- YouTube-Sounds werden als Link geteilt und laden sich bei deinen Freunden von selbst
- Eigene Sound-Dateien kannst du mitschicken

### 🎹 Hotkeys an einem Ort
- Eigenes Fenster mit allen Aktionen und nur den Buttons, die einen Sound haben, statt der langen Liste in TeamSpeak
- Taste direkt dort festlegen, mit Filter zum schnellen Finden
- Viele neue Hotkeys: letzter Sound, zufälliger Sound, nächste / vorherige Konfiguration, Wiederholen, Spotify,
  Schnellsuche, YouTube-Suche und mehr
- Button-Hotkeys per Taste abschalten, z. B. solange du im Spiel-Chat tippst

<p align="center">
  <img src="docs/images/hotkeys-de.png" alt="Hotkey-Fenster" width="480">
</p>

[Alle Hotkeys](#hotkeys)

### 🔍 Schnellsuche
- **Strg+K** oder ein eigener Hotkey, auch aus dem Spiel heraus
- Ein paar Buchstaben tippen, Enter spielt, **Umschalt+Enter** reiht ein
- Sucht in allen Konfigurationen, nichts dabei? Dann geht es bei YouTube weiter

<p align="center">
  <img src="docs/images/search-de.png" alt="Schnellsuche" width="480">
</p>

### 🎵 Player mit Warteschlange
- Zeigt, was läuft und was danach kommt, und lässt dich im Sound springen
- **Umschalt+Klick** auf einen Button spielt ihn nach dem aktuellen Sound
- Wiederholen für den aktuellen Sound oder fest pro Button, dazu Einblenden pro Button
- Start und Ende direkt in der Wellenform zuschneiden

<p align="center">
  <img src="docs/images/player-de.png" alt="Player-Leiste und Zuschneiden in der Wellenform" width="640">
</p>

### 🔊 Lautstärke, die passt
- **Gleichmäßig:** Sounds werden bei den Zuhörern nicht mehr von selbst immer lauter
- **Leiser, während ich rede:** Sounds machen Platz für deine Stimme
- **Angleichen:** leise und laute Dateien klingen ähnlich laut
- **Ausblenden** beim Stoppen, statt hart abzuschneiden

[Mehr zu Audio](#audio)

### 📊 Pegelanzeige
Zeigt, wie laut Stimme, Sounds und Spotify zusammen rausgehen: mit den letzten 10 Sekunden und einer Warnung, bevor es
übersteuert.

<p align="center">
  <img src="docs/images/spotify-meter-de.png" alt="Spotify-Regler und Pegelanzeige" width="600">
</p>

### 🔄 Updates mit einem Klick
Das Soundboard meldet neue Versionen und zeigt, was neu ist. Auf Wunsch schließt es TeamSpeak und öffnet das
Installationsprogramm.

### 🌴 Retro-Look, Deutsch und Englisch
- Retrowave-Design mit Neon-Buttons, *Dunkel* und *Hell* gibt es weiterhin
- Alles auf Deutsch und Englisch, jederzeit umschaltbar

Was in welcher Version dazukam, steht in den [Änderungen](CHANGELOG.md) (Englisch).

## Und das Bewährte
- Spielt fast jede Audio- und Videodatei (mp3, wav, flac, ogg, mp4, mkv, ...)
- Lautstärke, Farbe, Zuschnitt und Hotkey pro Button
- Bis zu 4 Konfigurationen mit eigenen Buttons

## Installation

**Windows:** TeamSpeak schließen, die `.ts3_plugin`-Datei aus dem
[neuesten Release](https://github.com/Denis-Pajaziti/retro-soundboard/releases/latest) herunterladen und doppelt
anklicken. Klappt das nicht, zieh die Datei auf `package_inst.exe` in deinem TeamSpeak-Ordner.

**Linux:** im TeamSpeak-Ordner ausführen, oder die Datei als Zip öffnen und den Inhalt von `plugins` nach
`~/.ts3client/plugins/` kopieren:
```bash
LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH ./package_inst <pfad-zur-datei>
```

**Updates:** Das Soundboard meldet sich, wenn es eine neue Version gibt. Es fragt erst, schließt dann TeamSpeak und
öffnet das Installationsprogramm. Sofort nachsehen: *Plugins → Retro Soundboard → Nach Updates suchen*.

## Spotify
Braucht Windows 10 (2004) oder neuer und die Spotify-App für den Desktop.

- Haken bei **Spotify** oben im Fenster setzen. Pausierst du Spotify, pausiert auch die Übertragung.
- *Spotify für die anderen* stellt ein, wie laut die anderen es hören. 100 % ist etwa so laut wie deine Stimme. Was du
  selbst hörst, stellst du in Spotify ein.
- Aufgenommen wird nur Spotify, kein anderes Programm.
- Dein Mikrofon geht nur auf, wenn du sprichst, auch mit Push-to-Talk.
- Der Haken bleibt nach einem Neustart gesetzt.

## Audio
Im Bereich **Audio** im Soundboard-Fenster:

- **Gleichmäßige Lautstärke für Zuhörer** (von Anfang an aktiv): Seit TeamSpeak 3.5.1 gleicht das TeamSpeak der Zuhörer
  jede Stimme automatisch an. Ein leiser Sound wird dort immer lauter, und deine nächsten Worte kommen viel zu laut an.
  Retro Soundboard sendet Sounds deshalb etwa so laut wie deine Stimme.
- **Leiser, während ich rede**: Sounds werden leiser, während du sprichst, und kommen sanft zurück
- **Lautstärke der Sounds angleichen**: leise und laute Dateien klingen ähnlich laut
- **Beim Stoppen ausblenden**: zweimal Stopp drücken beendet sofort

Die **Pegelanzeige** ist grau, solange TeamSpeak nichts sendet.

## YouTube
Öffnen mit dem **YouTube**-Button oder über *Plugins → Retro Soundboard → YouTube*.

- **Suchen** direkt in TeamSpeak, oder einen Video- oder Playlist-Link einfügen
- **Doppelklick** spielt ein Ergebnis sofort in den Channel, *Vorhören* spielt es nur für dich
- **Auf einen Button ziehen** speichert es dort. Links aus dem Browser kannst du genauso ablegen.
- **Zuletzt gespielt** merkt sich, was lief
- Fehlt die Audiodatei zu einem Button, wird sie beim Drücken neu geladen

Dafür wird [yt-dlp](https://github.com/yt-dlp/yt-dlp) gebraucht. Das YouTube-Fenster bietet an, es herunterzuladen. Ein
vorhandenes yt-dlp im `PATH` oder ein eigener Pfad gehen auch.

**Downloads klappen plötzlich nicht mehr?** Dann hat YouTube etwas geändert: In den YouTube-Einstellungen auf
*yt-dlp updaten* klicken. Neuere yt-dlp-Versionen laufen am besten, wenn [Deno](https://deno.com) installiert ist. Für
Videos mit Altersbeschränkung kannst du yt-dlp eigene Argumente mitgeben, z. B. `--cookies-from-browser firefox`.

Die Dateien liegen im TeamSpeak-Konfigurationsordner unter `retro_soundboard/youtube`, yt-dlp unter
`retro_soundboard/bin`.

## Hotkeys
Ein Klick auf **Hotkeys** oben im Fenster zeigt alle Aktionen und alle Buttons, die einen Sound haben:

- Button 1-200 drücken, Konfiguration 1-4 aktivieren, nächste / vorherige Konfiguration
- Alle Sounds stoppen, Pause / weiter
- Letzten Sound wiederholen, zufälligen Sound spielen, Wiederholen an/aus
- Lautstärke +/- 20 %, bei mir stumm, mich während der Wiedergabe stummschalten
- Ducking (leiser beim Reden) an/aus, Spotify an/aus
- Soundboard, YouTube-Suche oder Schnellsuche öffnen
- Button-Hotkeys an/aus, z. B. solange du im Spiel-Chat tippst

Entfernen kannst du Hotkeys in TeamSpeak unter *Extras → Optionen → Hotkeys*.

## Chat-Befehle
| Befehl | Wirkung |
|---|---|
| `/retro` | öffnet das Soundboard |
| `/retro stop` | stoppt die Wiedergabe |
| `/retro 5` | drückt Button 5 |

## Sprache
Deutsch ist voreingestellt, Englisch gibt es unter *Einstellungen → Sprache*. Die Hotkey-Liste von TeamSpeak und das
Plugin-Menü ziehen nach einem Neustart nach.

## Umstieg von RP Soundboard
Retro Soundboard ist ein eigenes Plugin und läuft neben RP Soundboard. Beim ersten Start übernimmt es einmalig deine
Buttons, Konfigurationen und Einstellungen. Nur Hotkeys musst du neu festlegen, weil TeamSpeak sie pro Plugin speichert.

## Dank und Lizenz
Retro Soundboard basiert auf [RP Soundboard](https://github.com/MGraefe/RP-Soundboard) von Marius Gräfe und steht unter
der [MIT-Lizenz](LICENSE). Es nutzt [FFmpeg](https://ffmpeg.org) (LGPL 2.1) und
[yt-dlp](https://github.com/yt-dlp/yt-dlp).
