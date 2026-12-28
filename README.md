# WinDeck (WinDeck + WinPad + WinBar)

Lightweight, native Direct2D fullscreen game launcher, multi-touch on-screen gamepad, and non-intrusive notification bar for Windows 10/11 (**x64** and **ARM64**). Works on any Windows PC, handheld, or tablet — no vendor lock-in.

## Components
- **WinDeck.exe** — Fullscreen controller/touch game library, folders, Steam QR/password login & headless DepotDownloader support, per-game resolution/window fitting, DXVK/VKD3D toggles, EN/RU/ZH UI.
- **WinPad.exe** — Multi-touch virtual gamepad overlay + quick in-game sidebar (brightness, volume, refresh rate, screenshots, keyboard, window modes, custom layouts).
- **WinBar.exe** — Focus-free top notification banner for Windows notifications, calls, and SMS.

## Downloads
Grab prebuilt `WinDeck-x64.zip` (standard Windows PCs/handhelds) or `WinDeck-arm64.zip` (Windows ARM64 devices) from [Releases](../../releases).

## Build from Source
Requires `llvm-mingw` (`x86_64-w64-mingw32-clang++` or `aarch64-w64-mingw32-clang++`):
```bash
./build.sh x86_64   # or: ./build.sh aarch64
```
