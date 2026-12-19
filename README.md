# Solaris

Solaris is a Windows viewer for VALORANT. It stretches the center of the game image horizontally while keeping the edges visible by default. Your desktop resolution stays the same.

[**Download Solaris.exe**](https://github.com/Calriz69/Solaris/releases/latest/download/Solaris.exe)

![Solaris showing the recommended 1920 × 1440 crop and the editable shortcut](preview.png)

## Quick start

1. Use Windows 11 x64 with a widescreen primary display and Direct3D 11. Close any older copies of Solaris to free their keyboard shortcuts.
2. Run VALORANT on your primary display in **Windowed Fullscreen** at desktop resolution.
3. Open Solaris.exe and select the recommended resolution to enable stretch. Switch back to VALORANT to see the effect.

| Action | Default shortcut |
| --- | --- |
| Toggle stretch | Ctrl + Alt + F8 |
| Show or hide the menu | Insert |
| Quit Solaris | Ctrl + Alt + F9 |

## Change the toggle shortcut

Click **Edit** next to **Toggle shortcut**, then press a key, optionally holding Ctrl, Alt or Shift. Press Esc to cancel. You can use letters, digits, numpad digits, function keys except F12, Space, Home, End, Pause, Page Up or Page Down. Insert and Ctrl + Alt + F9 are reserved. If a shortcut is unavailable, the previous binding stays active.

Shortcuts are global while Solaris is running. Choose a combination you do not use for typing or playing. Solaris saves the shortcut in **%LOCALAPPDATA%\Solaris\config.ini**. To reset it, close Solaris and remove the ToggleStretch entry under [Shortcuts]. The default returns on the next launch.

## Display and HUD

Solaris recommends the largest centered 4:3 crop that fits the display. A 1920 × 1080 desktop gives 1440 × 1080. A 2560 × 1440 desktop gives 1920 × 1440. Select the recommendation again after changing display resolution.

**Protect HUD** keeps the outer quarters, top 10% and bottom 24% at their original positions. The transition compresses parts of the scene between the center and edges. Solaris receives one combined image, so large or repositioned HUD elements may extend into the transition. Turn this option off for a uniform stretch that crops both sides. Toggle stretch off when using game menus.

Windows Graphics Capture and GPU presentation can add latency. Performance depends on your system. Close Solaris if capture is blocked or the image goes black. Solaris does not save gameplay images or modify game files.

Solaris is an independent project with no endorsement from Riot Games. Follow the game rules. [Riot's patch 9.09 notes](https://playvalorant.com/en-us/news/game-updates/valorant-patch-notes-9-09/) discuss the earlier 4:3 FOV issue. Solaris scales the rendered image.

## Build from source

Use w64devkit with GCC 16.2 and MinGW-w64 headers for Windows Graphics Capture. With g++ on your PATH, run the following in PowerShell from the repository root.

```powershell
.\build.cmd
```

The build produces Solaris.exe in the same directory.

## License

[MIT](LICENSE)
