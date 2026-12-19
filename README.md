# Solaris

Ein Windows-Viewer für VALORANT. Solaris zeigt einen mittigen 4:3-Ausschnitt des Spielfensters auf dem gesamten Hauptmonitor an. Die Windows-Auflösung bleibt erhalten.

[**Solaris.exe herunterladen**](https://github.com/Calriz69/Solaris/releases/latest/download/Solaris.exe)

![Solaris auf einem 1440p-Monitor](preview.png)

## Schnellstart

1. Windows 11 x64 mit einem Breitbild-Hauptmonitor und Direct3D 11 verwenden. Ältere Stretch-Viewer vorher schließen, damit die Tastenkürzel frei sind.
2. VALORANT auf dem Hauptmonitor im Fenstervollbild mit Desktopauflösung starten.
3. Solaris.exe öffnen, auf die empfohlene Auflösung klicken und zum Spiel wechseln. Der Klick aktiviert Stretch. Die Ansicht erscheint bei aktivem Spielfenster.
4. **Strg + Alt + F8** schaltet die Ansicht um. **Strg + Alt + F9** beendet Solaris.

Solaris nimmt die größte passende 4:3-Fläche mit voller Höhe in Dreierschritten. Bei 1920 × 1080 ergibt das 1440 × 1080, bei 2560 × 1440 sind es 1920 × 1440. Nach einem Auflösungswechsel die Empfehlung erneut wählen.

## Grenzen

Die Seiten des Bildes einschließlich Teilen der Benutzeroberfläche werden abgeschnitten. Für Menüs die Ansicht ausschalten. Windows Graphics Capture und die GPU-Ausgabe können zusätzliche Verzögerung verursachen. Die Bildrate hängt vom System ab. Bei schwarzem Bild oder blockierter Aufnahme Solaris schließen. Die App speichert keine Spielbilder und verändert keine Spieldateien.

Unabhängiges Projekt ohne Freigabe durch Riot Games. Beachte die geltenden Spielregeln. [Riot beschreibt den früheren 4:3-FOV-Fehler in Patch 9.09](https://playvalorant.com/en-us/news/game-updates/valorant-patch-notes-9-09/). Solaris skaliert das bereits gerenderte Bild.

## Selbst kompilieren

Windows x64, w64devkit mit GCC 16.2 und aktuellen MinGW-w64-Headern für Windows Graphics Capture. Im Projektordner mit g++ im PATH unter PowerShell ` .\build.cmd` ausführen. Die Ausgabe ist Solaris.exe.

MIT-Lizenz, siehe [LICENSE](LICENSE).
