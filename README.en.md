<p align="center"><img src="resources/logo.png" width="128" alt="Hoshi logo"></p>

# Hoshi

*[Version française : README.md](README.md)*

Hoshi brings all your games together in one app, from the NES to the Switch 2, and now the Xbox Series. It installs and updates the emulators for you, tidies your games and protects your saves. The interface is available in English and French.

Hoshi contains no emulation code. It drives the best open-source emulators, each maintained by its own team:

| Console | Supported emulators | Install and updates |
|---|---|---|
| NES | Mesen, ares | automatic (GitHub) |
| Super Nintendo | Snes9x, Mesen, ares | automatic (GitHub) |
| Game Boy, Game Boy Color, Game Boy Advance | mGBA, Mesen, ares | automatic (GitHub) |
| Nintendo 64 | Rosalie's Mupen GUI (RMG), ares | automatic (GitHub) |
| Nintendo DS / DSi | melonDS, DeSmuME | automatic (GitHub) |
| Nintendo 3DS | Azahar, Citra | Azahar automatic; Citra detected (discontinued) |
| GameCube, Wii | Dolphin | automatic (official website, .7z archive) |
| Wii U | Cemu | automatic (GitHub) |
| Switch | Eden, Ryujinx (Ryubing), Citron, Lichii | Eden, Lichii and Ryujinx automatic; Citron detected |
| Switch 2 | Lichii (very experimental), `.nup`, `.nsp`, `.xci` formats | automatic (GitHub) |
| Xbox Series X|S | XSEmu (very experimental, Windows), VIctory Launcher and VODKA for GTA VI, unpacked GDK games | automatic (GitHub) |
| PC games and fan games | none: launched directly | — |

## Getting started

1. On Windows, unzip `Hoshi-windows-x64.zip` into a personal folder, for example `C:\Games\Hoshi`. Avoid Program Files.
2. Run `Hoshi.exe`. Windows may show "Windows protected your PC" because the app is not signed: click **More info**, then **Run anyway**.
3. On first launch, the welcome screen asks for your language and where your games are. The recommended choice creates a `Nintendo Games` folder in your home folder.
4. Drop your games on the window: each one is recognized, sorted by console and gets its cover.
5. Double-click a game. If its emulator is missing, choose **Install and play**.

Hoshi provides no games, keys, BIOS or firmware. Use copies of your own games and the system files dumped from your own consoles.

### Linux
Download `Hoshi-linux-x86_64.AppImage` from the [Releases](https://github.com/kgdivin/hoshi/releases/latest) page, make it executable (right-click > Properties > Allow executing, or `chmod +x`), then double-click it. It needs a distribution from 2022 or later (Ubuntu 22.04, Fedora 36, Debian 12…).

- Emulators install in one click as AppImages when their team publishes one. Dolphin does not: install it with Flatpak or your distribution, and Hoshi finds it.
- Emulators installed with Flatpak, with your distribution, or dropped as AppImages in `~/Applications`, `~/AppImages` or Downloads are detected, along with their saves.
- Windows fan games (`Game.exe`) run through Wine when it is installed.
- Hoshi can update itself by replacing its AppImage when an update repository is set in Settings > Updates.

### macOS (beta)
Download `Hoshi-macos.dmg` from the [Releases](https://github.com/kgdivin/hoshi/releases/latest) page, open it and drag Hoshi into Applications. On first launch, right-click Hoshi > **Open**, then confirm: the app is not signed with an Apple developer account.

- The macOS version has not been tried with real emulators yet: it is a beta.
- Hoshi finds the emulators installed in Applications (Dolphin, mGBA, melonDS, Azahar, Cemu, Ryujinx…). Installing them stays manual: the Emulators page opens their official website.
- Works on Intel and Apple Silicon Macs, macOS 12 or later. Controllers are not supported on Mac yet.
- To update, Hoshi opens the page of the new version: replace the app in Applications.

## What Hoshi does

- **Library.** Games are recognized from their header, not only their extension. Updates and DLC are attached to their game. Covers are downloaded automatically (GameTDB, libretro-thumbnails, Eden boxart), and you can pick your own image.
- **Emulators.** Hoshi finds the emulators already on your PC, installs the missing ones from their official sources, and checks for updates every day. Nothing is installed without your click. Before each update your saves are backed up, only the program files are replaced, and **Go back to the previous version** undoes the last update.
- **Update from a file.** Already downloaded a new emulator version? Drop the `.zip`, `.7z`, `.exe` or `.msi` on the window.
- **Saves.** Saves of every emulator, and the `.sav` files next to your games, are backed up every week and before each emulator update. A restore first backs up the current state.
- **Tidy my files.** Sorts games, updates, DLC, emulators and backups into separate folders (`Games\Switch`, `Updates\Switch`, `DLC\Switch`, `Emulators\…`, `Saves`). A preview shows every move first, and the whole tidy-up can be undone.
- **Switch 2.** Lichii `.nup` packages are read directly (title, icon, bundled updates and DLC). Decompressed games (a `base` folder with `exefs` and `romfs`) are named from their title ID.
- **PC games and fan games.** RPG Maker, Pokémon Essentials, Pokémon SDK and RPG Maker MV/MZ games are recognized and launched directly, without an emulator.
- **Controller.** The whole app can be driven with an Xbox or XInput-compatible controller.
- **Xbox Series X|S (Windows, very experimental).** Unpacked GDK games (a folder with `MicrosoftGame.config`) run with [XSEmu](https://github.com/zortos293/XSEmu), an independent open-source project. Hoshi installs and updates XSEmu with its XSEmu Launcher, detects an XSEmu you already unpacked, and backs up its saves. It needs a recent DirectX 12 GPU (Shader Model 6.6 and mesh shaders) and Gaming Services. No keys or BIOS are needed.
- **GTA VI with VIctory (Windows).** Hoshi drives [VIctory Launcher](https://victory.alxr.eu/), the launcher of VIctory-NVIDIA, which runs the Xbox Series version of GTA VI on PC. You need your own copy of the game (a folder with `game_scarlett_master.exe`): add it with **+ > Add an Xbox Series game (folder)…** or by dropping the folder; Hoshi picks VIctory automatically for that game, tells it where the game is, installs and updates `victory-launcher.exe` from its official GitHub page, and finds one you already downloaded.
- **GTA VI with VODKA (Windows).** [VODKA](https://vodka.build/) is another launcher for the Xbox Series version of GTA VI. Hoshi installs and updates `vodka-win64.zip` from its official server ([git.vodka.build](https://git.vodka.build/skuza/vodka/releases)). Before your first game, click **Open VODKA Launcher** on its card and install its components under **Runtimes**. To play with VODKA instead of VIctory, choose it for the **Xbox Series X|S** console (Emulators > Emulator used for each console) or just for GTA VI in the game's details; Hoshi tells it where the game is and starts the game directly (`--play`). The game starts in borderless fullscreen; **Alt+Enter** switches to a window.
- **My PC.** Analyzes your processor, memory, graphics card, DirectX 12 (Shader Model 6.6, mesh shaders) and Vulkan, and shows for each console the minimum and recommended specs with a verdict for your PC (**Great**, **Playable** or **Too weak**), also shown on each game. For PC games, Hoshi's own checker reads a game's minimum and recommended requirements from its Steam page and compares them line by line with your PC; it also shows whether 7-Zip is installed (for games split into several archives).
- **Game settings (My PC).** For every game: Hoshi starts [Magpie](https://github.com/Blinue/Magpie) (free FSR/NIS upscaling of any window) and [Lossless Scaling](https://store.steampowered.com/app/993090/) (paid frame generation for any game) with each game when they are on your PC, and points to your driver's features (NVIDIA Smooth Motion and Image Scaling, AMD Fluid Motion Frames and Radeon Super Resolution). FPS for every game through [PresentMon](https://github.com/GameTechDev/PresentMon), Intel's official open-source tool (Windows asks for permission once, then you sign out and back in; or turn on “Ask every game” to approve it as each game starts): live FPS, min, max, average and 1% low, with the average saved per game. Lossless Scaling is set up for your card and display and turned on by itself when the game appears. Also: a performance overlay (FPS stats, CPU and GPU load and temperature, memory; Ctrl+Shift+F in game), a **Stop the game** button, in-game FPS counters for Dolphin and VIctory, DLSS and frame generation for VIctory, FSR for Ryujinx, internal resolution for Dolphin and Ryujinx, Windows HDR (now or only while playing), Auto HDR, the most powerful GPU for emulators, windowed-game optimizations, Game Mode, emulator priority, high-performance power plan while playing, no sleep. Everything is put back when the game ends.
- **Ocarina of Time co-op (Windows, experimental).** On the Ocarina of Time remake's page, **Play co-op** installs and starts [OoT Co-op](https://github.com/daurosk/oot-remake-multiplayer), an independent fan project for online play with up to 16 players. Hoshi downloads the kit from the project's page and contains none of it. The kit builds a PC version of the game from your own file (10 to 45 minutes the first time, about 60 GB free, an RTX 20 or RX 6000 card or newer, 16 GB of memory).

## Shortcuts

| Action | Keyboard | Controller (XInput) |
|---|---|---|
| Move | Arrow keys | D-pad or left stick |
| Play / confirm | Enter or double-click | A |
| Back | Esc | B |
| Game menu | Right-click | X |
| Favorite | Ctrl+D | Y |
| Previous / next console | Ctrl+PgUp / Ctrl+PgDn | LB / RB |
| Search | Ctrl+F, or just type | |
| Look for new games | F5 | |
| Fullscreen | F11 | Start |
| Settings | Ctrl+, | |
| Home to My PC tabs | Ctrl+1 to Ctrl+5 | |
| Performance overlay (in game) | Ctrl+Shift+F | |

## Good to know

- **Leaving fullscreen.** When a game starts in fullscreen, Hoshi shows the key that leaves it on top of the game: **F11** for melonDS, Azahar, Citra, Mesen, Eden, Citron, Lichii and Ryujinx; **Alt+Enter** for Dolphin (Esc stops the game), DeSmuME, Snes9x, Rosalie's Mupen GUI and VODKA; **Esc** for mGBA and Cemu. melonDS has no key set out of the box: Hoshi sets F11 (“Toggle fullscreen”) before each game unless you already chose one. ares always opens in a window, since it has no key to leave fullscreen out of the box. To open every game in a window, turn off “Launch games in fullscreen” in Settings.
- **Sending Hoshi to a friend.** Give them the link to the [Releases](https://github.com/kgdivin/hoshi/releases/latest) page, where they pick the file for Windows, Linux or macOS; Hoshi then updates itself. You can also send them the zip file directly. Your games, settings and saves are not in it: they are kept in `%APPDATA%\Hoshi` on your PC.
- **Home and navigation.** Clicking the Hoshi logo goes home; an opening animation plays at startup (can be turned off in Settings). Tabs at the top lead to Home, Games, Emulators, Saves and My PC (Ctrl+1 to Ctrl+5). Home shows the game to resume in large, then your consoles as a constellation from the NES (1983) to the Switch 2 (2025): each console is a star in its own color, bigger when it has more games. Rows for recently played, favorite and recently added games follow. In Games, chips filter by category or console, and the selected game is shown in large over its blurred art.
- **Language.** Hoshi follows the Windows language (French if Windows is in French, English otherwise). To change it, click the **FR / EN** button at the top right (or **Settings > Launch and display > Language**): Hoshi restarts right away in the chosen language. Folders created by "Tidy my files" keep the names chosen at the first tidy-up, even if you change the language later.
- **Coming from Playnest or Cartouche?** Hoshi is the new name of Playnest (and Cartouche before it). On first launch your library, settings, covers and installed emulators are taken over automatically.
- **Stopping a copy.** While games are being added (or files tidied), the bubble at the bottom of the window shows the progress and time left; **Stop copying** interrupts it right away: games already copied stay, the partial file is deleted and the original stays put.
- **Portable mode.** Create a `portable.txt` file next to the executable: everything then stays in `data\`.
- **Modding.** Copy `resources/emulators.json`, `resources/systems.json` or `resources/requirements.json` into the data folder to add a fork, change arguments or add a console without recompiling. English texts live in `resources/lang/en.json`.

## Building

Qt 6.4 or newer (Core, Gui with private headers, Widgets, Network, Concurrent), CMake 3.21 or newer and a C++17 compiler.

```sh
# Linux
sudo apt install qt6-base-dev qt6-base-private-dev libsdl2-dev cmake ninja-build
cmake -S . -B build -G Ninja && cmake --build build

# Windows (MSVC + official Qt)
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64 && cmake --build build
windeployqt build\Hoshi.exe
```

## Licenses

- Unbounded and Figtree fonts: SIL Open Font License 1.1.
- Qt 6 is used under LGPLv3. The single-file executable links Qt statically: if you redistribute it, provide the source code too so it can be relinked against another Qt version.
- The emulators, 7-Zip and the Visual C++ runtime belong to their authors. They are downloaded from their official sources, only when you ask.
- "Nintendo" and the names of its consoles and games are trademarks of Nintendo. Hoshi is not affiliated with Nintendo.
