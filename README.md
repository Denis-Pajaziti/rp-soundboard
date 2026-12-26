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

## ✨ Neu

### 🎧 Spotify in den Channel
Haken bei **Spotify** setzen, und alle hören die Musik aus deiner Spotify-App. Wie laut sie bei den anderen ankommt,
stellst du mit einem eigenen Regler ein. Dein Mikrofon geht dabei nur auf, wenn du sprichst. [Mehr dazu](#spotify)

### 📊 Pegelanzeige
Zeigt, wie laut Stimme, Sounds und Spotify zusammen rausgehen, mit den letzten 10 Sekunden und einer Warnung, bevor es
übersteuert.

<p align="center">
  <img src="docs/images/spotify-meter-de.png" alt="Spotify-Regler und Pegelanzeige" width="600">
</p>

### 🔊 Gleichmäßige Lautstärke
Sounds werden bei den Zuhörern nicht mehr von selbst immer lauter. Auf Wunsch werden sie leiser, während du redest.
[Mehr dazu](#audio)

### 🎵 Player mit Warteschlange
Im laufenden Sound springen, wiederholen und Sounds einreihen: **Umschalt+Klick** spielt einen Button nach dem aktuellen
Sound. Start und Ende schneidest du direkt in der Wellenform zu.

<p align="center">
  <img src="docs/images/player-de.png" alt="Player-Leiste und Zuschneiden in der Wellenform" width="720">
</p>

### Außerdem neu
| | |
|---|---|
| 🔍 **Schnellsuche** | **Strg+K**, ein paar Buchstaben tippen, Enter: findet Sounds in allen Konfigurationen |
| ⌨️ **Hotkey-Fenster** | alle Hotkeys an einem Ort sehen und festlegen |
| 📦 **Boards teilen** | eine ganze Konfiguration als eine `.rsboard`-Datei an Freunde schicken |
| 🔄 **Updates** | neue Versionen direkt aus TeamSpeak installieren |
| 🌍 **Deutsch und Englisch** | jederzeit umschaltbar |

Was in welcher Version dazukam, steht in den [Änderungen](CHANGELOG.md) (Englisch).

## Alle Funktionen
- Spielt fast jede Audio- und Videodatei (mp3, wav, flac, ogg, mp4, mkv, ...)
- [YouTube](#youtube): suchen, vorhören, abspielen und auf Buttons speichern
- Pro Button Lautstärke, Farbe, Zuschnitt, Wiederholen, Einblenden und Hotkey
- Drei Designs: *Retro*, *Dunkel* und *Hell*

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
