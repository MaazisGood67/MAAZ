# MaazXlauncher

Lightweight **native** launcher (no WebView, no browser, no Microsoft sign-in).

Same role as the Falcon WebView launcher for offline play, without the web view or Microsoft sign-in: find the game next to the exe, prepare Minecraft 26.3 from local files, set an offline username + Graphics API, then start it with the right flags.

## Features

- Detects `%APPDATA%\Migurinth\meta\versions\26.3`; verifies the local jar against its SHA-1 and verifies the asset index against its SHA-1 or Mojang's verified official bytes
- If Migurinth reserialized the index without changing its JSON, downloads the official index once, verifies its SHA-1 and deep JSON equality, then caches the official bytes for offline reuse
- Extracts only `assets/` and `data/` into `%LOCALAPPDATA%\MaazX\game\26.3`
- Materializes Migurinth's hashed sound/language objects into the unpacked assets tree and repairs missing or corrupt cached files
- Reuses Falcon's exported data tables when present; the first preparation may download the launcher's checksummed table archive. Later launches work offline
- **Browse...** selects an unpacked assets folder or complete Falcon game folder; **Use Auto** returns to Migurinth detection
- Java-compatible offline UUID derived from `OfflinePlayer:<name>`; no Microsoft account, WebView2, or browser
- Settings and the manual folder selection are saved to `maazx_launcher.ini` next to the launcher
- Passes `--username`, `--uuid`, `--graphics-api`, `--assets`, and `--data` to the game
- Looks for `CraftEngine.exe` / `Falcon.exe` / `MaazX.exe` next to the launcher

`MAZAX_MIGURINTH_ROOT` overrides the Migurinth `meta` folder. `MAZAX_CACHE_ROOT` overrides the private cache root.

## DX10 status

| Place | DX10 option |
| --- | --- |
| **In-game** | Options → Video Settings → **Graphics API** → Direct3D 10 |
| **This launcher** | Graphics API combo → Direct3D 10 → launches with `--graphics-api direct3d10` |
| **Renderer** | Actual rendering depends on the linked game backend; the launcher never claims a fallback is DX10 |

CLI also accepts: `--graphics-api opengl|vulkan|direct3d10` (or `d3d10` / `dx10`).

## Build and test (Windows)

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
cmake --build build --config Release --target maazx_offline_tests
ctest --test-dir build -C Release --output-on-failure
```

Output: `build/Release/MaazXlauncher.exe` (or `build/MaazXlauncher.exe`).

Put it next to `CraftEngine.exe` or `Falcon.exe` and run.

## GitHub Actions

`.github/workflows/windows-dx10.yml` builds the client and native launcher on Windows, runs `maazx_offline_tests`, uploads the verified launcher, and builds the homepage plus `/maazx.html`. The combined DX10 artifact is refused while the window path still falls back to OpenGL.

## Build (Linux)

```bash
cmake -S . -B build
cmake --build build
./build/MaazXlauncher --username MaazX67 --graphics-api direct3d10
```

The automatic Migurinth extraction flow is Windows-only.

## Offline note

This launcher creates local/offline accounts only. Online-mode servers will refuse them.
