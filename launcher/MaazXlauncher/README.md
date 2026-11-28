# MaazXlauncher

Lightweight **native** launcher (no WebView, no browser, no Microsoft sign-in).

Same role as the Falcon WebView launcher for offline play: find the game next to the exe, let you set username + Graphics API, then start it with the right flags.

## Features

- **Username** field (default `MaazX67`, offline UUID)
- **Graphics API** dropdown: OpenGL · Vulkan · Direct3D 10
- Settings saved to `maazx_launcher.ini` next to the launcher (Windows) or `~/.config/maazx_launcher.ini` (Linux)
- Passes `--username`, `--uuid`, `--graphics-api` to the game
- Looks for `CraftEngine.exe` / `Falcon.exe` / `MaazX.exe` (Windows) or `./CraftEngine` / `./Falcon` / `./MaazX` (Linux)

## DX10 status

| Place | DX10 option |
| --- | --- |
| **In-game** | Options → Video Settings → **Graphics API** → Direct3D 10 (saved as `graphicsBackend:direct3d10`) |
| **This launcher** | Graphics API combo → Direct3D 10 → launches with `--graphics-api direct3d10` |
| **Renderer** | Choice is stored; the window still draws with **OpenGL** until a D3D10 backend is linked |

CLI also accepts: `--graphics-api opengl|vulkan|direct3d10` (or `d3d10` / `dx10`).

## Build (Windows)

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
```

Output: `build/Release/MaazXlauncher.exe` (or `build/MaazXlauncher.exe`).

Put it next to `CraftEngine.exe` or `Falcon.exe` and run.

## Build (Linux)

```bash
cmake -S . -B build
cmake --build build
./build/MaazXlauncher --username MaazX67 --graphics-api direct3d10
```

## Offline note

This launcher is offline-only. Online-mode servers will refuse the account.
