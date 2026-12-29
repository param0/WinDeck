<a href="https://param0.github.io/WinDeck/?lang=en"><img src="docs/img/windeck-steam-en.webp" width="100%" alt="WinDeck: games, gamepad and alerts"></a>

# WinDeck

Three light native Direct2D programs for Windows 10 and 11 (x64 and ARM64): a full-screen game library, a multi-touch on-screen gamepad, and a notification bar that never steals focus from a game.

**[Download](../../releases/latest)** &nbsp;·&nbsp; **[Try it in your browser](https://param0.github.io/WinDeck/?lang=en#try)** &nbsp;·&nbsp; [Project page](https://param0.github.io/WinDeck/?lang=en) &nbsp;·&nbsp; [По-русски](README.ru.md)

## Why it exists

### Launch a game in one tap

The regular Windows desktop is awkward without a mouse, and heavy launchers eat memory before the game even starts. WinDeck.exe is about one megabyte, renders smoothly on Direct2D at 60–120 fps, answers to a controller, touch or keyboard, groups games into folders and fetches cover art. You can sign in to Steam with a QR code or password and install games right from the library.

### Play on a touch screen like on a handheld

WinPad.exe draws a translucent multi-touch gamepad over any game: left stick, right camera touch pad, D-pad and buttons that send regular keyboard and mouse input. The layout editor opens right over the game so you can drag controls with a finger and save a profile. A quick sidebar slides in for brightness, volume, refresh rate, screenshots, keyboard and window fitting.

### Notifications that never kick you out

An incoming call or message usually throws a full-screen game back to the desktop. WinBar.exe shows a clean top pill without stealing focus (WS_EX_NOACTIVATE): read an SMS, send a quick reply or answer a call without losing control of the game.

## Interface

<p>
<img src="docs/img/winpad-play-en.webp" width="49.4%" alt="WinPad over a game">
<img src="docs/img/winpad-menu-en.webp" width="49.4%" alt="WinPad quick sidebar">
</p>
<p>
<img src="docs/img/winpad-edit-en.webp" width="49.4%" alt="WinPad layout editor">
<img src="docs/img/windeck-opts-en.webp" width="49.4%" alt="WinDeck graphics settings">
</p>
<p>
<img src="docs/img/winbar-call-en.webp" width="49.4%" alt="WinBar: incoming call">
<img src="docs/img/winbar-sms-en.webp" width="49.4%" alt="WinBar: quick SMS reply">
</p>

On the [project page](https://param0.github.io/WinDeck/?lang=en#try) you can try an interactive copy right in your browser without downloading anything.

## Details

- Native C++17 and Direct2D: no Electron, no browser engine, minimal memory footprint
- Prebuilt binaries for standard PCs and handhelds (x64) as well as Windows ARM64
- Four built-in WinPad profiles (FPS, RPG, racing, platformer) plus unlimited custom layouts
- Steam integration: QR or password login, game library, covers, installs without running the heavy client
- Per-game settings: DXVK/VKD3D toggles, FPS cap, window fitting and linked gamepad profile
- English, Russian and Chinese UI with instant switching

## Download

Grab the ready-made build from the [latest release](../../releases/latest):

- **WinDeck-x64.zip** — For regular PCs, laptops, tablets and handhelds running Windows x64
- **WinDeck-arm64.zip** — For laptops and phones running Windows 11 ARM64

<details>
<summary><b>Build from source</b></summary>
<br>

Built on Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (supports `x86_64` and `aarch64`):

```bash
./build.sh x86_64   # or ./build.sh aarch64
```

The resulting `WinDeck.exe`, `WinPad.exe` and `WinBar.exe` are placed in `out/<arch>/`.

</details>

## Questions

<details>
<summary><b>Do I need a nubia Z60 Ultra to use WinDeck?</b></summary>
<br>

No. All three programs run on any PC, tablet or handheld with Windows 10/11 (x64 or ARM64). Phone-specific switches such as bypass charging appear only when those drivers are present.

</details>

<details>
<summary><b>Can I run WinPad or WinBar by themselves?</b></summary>
<br>

Yes. Each program is standalone: you can use just the WinPad.exe on-screen gamepad or just the WinBar.exe notification bar without opening the launcher.

</details>

<details>
<summary><b>Where are settings and gamepad profiles saved?</b></summary>
<br>

In %APPDATA%\WinDeck (library.ini, covers\ and profiles\*.cfg). Almost nothing goes into the registry, so it is easy to back up or move to another PC.

</details>

---

Part of the [Windows 11 on nubia Z60 Ultra](https://github.com/param0/Nubia-Z60-Ultra-Windows) ecosystem, runs on any Windows 10/11 PC, tablet or handheld.
