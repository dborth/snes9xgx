<h1 align="center"><img src="data/svg/logo/logo.svg" alt="Snes9x GX" width="380"></h1>

[github.com/dborth/snes9xgx](https://github.com/dborth/snes9xgx) — GPL licensed

Snes9x GX is a Super Nintendo / Super Famicom emulator for the **Nintendo GameCube**, **Wii**, **Wii U**, and **Switch**, plus a native **Linux** build for SteamOS and the desktop, built on [Snes9x](http://www.snes9x.com) and the shared [`libgui`](https://github.com/dborth/libgui) UI/driver framework.

Snes9x GX is homebrew — it isn't signed by Nintendo, so your console needs to be set up to run unsigned code first. If you haven't done that yet, jump to **[Installation](#installation)** below; it links to a step-by-step guide for whichever console you have.

## Nightly Builds

Every push builds automatically. Grab the latest continuous-integration build:

| Platform                    | Status                             | Download                                      |
|-----------------------------|------------------------------------|-----------------------------------------------|
| Wii / vWii                  | [![Build Status][Build]][Actions]  | [![Download][Download]][snes9xgx-wii]         |
| GameCube                    | [![Build Status][Build]][Actions]  | [![Download][Download]][snes9xgx-gamecube]    |
| Wii U                       | [![Build Status][Build]][Actions]  | [![Download][Download]][snes9xgx-wiiu]        |
| Switch                      | [![Build Status][Build]][Actions]  | [![Download][Download]][snes9xgx-switch]      |
| Linux (SteamOS)             | [![Build Status][Build]][Actions]  | [![Download][Download]][snes9xgx-linux]       |

[Actions]: https://github.com/dborth/snes9xgx/actions/workflows/build.yml
[Build]: https://github.com/dborth/snes9xgx/actions/workflows/build.yml/badge.svg
[Download]: https://img.shields.io/badge/Download-blue
[snes9xgx-wii]: https://github.com/dborth/snes9xgx/releases/download/Pre-release/Snes9xGX-Wii.zip
[snes9xgx-gamecube]: https://github.com/dborth/snes9xgx/releases/download/Pre-release/Snes9xGX-GameCube.zip
[snes9xgx-wiiu]: https://github.com/dborth/snes9xgx/releases/download/Pre-release/Snes9xGX-WiiU.zip
[snes9xgx-switch]: https://github.com/dborth/snes9xgx/releases/download/Pre-release/Snes9xGX-Switch.zip
[snes9xgx-linux]: https://github.com/dborth/snes9xgx/releases/download/Pre-release/Snes9xGX-Linux.tar.gz

> The Wii build also runs unmodified in **vWii** (the Wii U's built-in Wii-compatibility mode), including via Virtual Console-style injection. The Wii U build is a separate, **native** Wii U (Aroma) application — see [Wii U](#wii-u) below for how the three options compare.

## Table of Contents

- [Features](#features)
- [Installation](#installation)
  - [All Platforms: SD Card & Folder Layout](#all-platforms-sd-card--folder-layout)
  - [Wii](#wii)
  - [GameCube](#gamecube)
  - [Wii U](#wii-u)
  - [Switch](#switch)
  - [Linux (SteamOS)](#linux-steamos)
- [Autoboot (Wii)](#autoboot-wii)
- [A Game in Its Own App (Wii U)](#a-game-in-its-own-app-wii-u)
- [Initial Setup](#initial-setup)
- [Configuration](#configuration)
  - [Button Mappings](#button-mappings)
  - [Video](#video)
  - [Emulation](#emulation)
  - [Storage](#storage)
  - [Menu](#menu)
  - [Language & Custom Fonts](#language--custom-fonts)
  - [Artwork](#artwork)
  - [Network Shares (SMB)](#network-shares-smb)
- [Game List](#game-list)
  - [Modes](#modes)
  - [Layouts](#layouts)
  - [Controls](#controls)
  - [Favorites](#favorites)
- [Gameplay](#gameplay)
- [Saves](#saves)
- [Cheats](#cheats)
- [Turbo Mode](#turbo-mode)
- [Importing and Exporting Cartridge Saves](#importing-and-exporting-cartridge-saves)
- [Satellaview (BS-X)](#satellaview-bs-x)
- [Building from Source](#building-from-source)
- [Credits](#credits)
- [Links](#links)

> 📜 Looking for version notes? They're in the **[CHANGELOG.md](CHANGELOG.md)**.

---

## Features

- Based on Snes9x, with the faster Blargg S-SMP audio module
- Wiimote, Nunchuk, Wii Classic Controller, Wii U Pro Controller, and GameCube Controller support, plus the Switch Pro Controller and Joy-Cons (pair, handheld, or a single Joy-Con held sideways), and on Linux any gamepad SDL knows, plus keyboard and mouse
- **Wii U GamePad** support — full touch + buttons on the **native Wii U build**; buttons/sticks and display (no touch) on **vWii via Virtual Console-style injection** — see [Wii U](#wii-u)
- Native Wii U, Switch and Linux versions have a **GPU shader-based ScaleFX** upscaler (GX2 on Wii U, deko3d on Switch, Vulkan on Linux). Wii U and Switch output up to **1080p**; Linux draws at the display's resolution
- **Switch touch screen** support in the menus, and the same game list, saves, cheats and network shares as every other version — see [Switch](#switch)
- **Wii only:** Retrode, Xbox 360, DualShock 4 (wired), and Hornet USB controller support; Mayflash PC044 / MF105 SNES-to-USB adapter support
- SNES Superscope, Mouse, and Justifier support, remappable per input device. Loading a game in the built-in list plugs in the accessory or Multitap it takes; choosing another from the Controller menu lasts until a game is loaded again. With the Mouse in port 2, Player 1 works both it and the pad: without a pointer, the left stick moves the Mouse and the D-pad stays with the pad
- **USB mouse** support on **Wii, Wii U, Switch and Linux** — it moves the pointer in the menus and aims the Super Scope, Justifier and SNES Mouse (left click is A, right click is B, middle click is X; the Super Scope's middle click pauses)
- **USB pen tablet** support on **Wii** (Wacom, XP-Pen, Huion and other tablets that describe their pen to the system) — the pen points like the mouse: the tip is A, the lower side switch B, the upper one X
- **Game list** with three modes, **Browse | Favorites | Recent**, and three layouts, **List**, **Cover Flow** and **Grid**. Press **+** (**Start** on GameCube) on a game to mark it with a star: Favorites collects every starred game across SD, USB and SMB, and Recent shows the last 8 games you played. The button tips on the page follow whichever controller you are using. See [Game List](#game-list)
- Cheat code support (`.cht` files)
- Cover art / screenshot / artwork preview support
- Satellaview (BS-X) support
- Save Mode: automatically resume from a Snapshot, keep the Cartridge Save, or manage everything yourself
- Fully customizable, per-controller button mappings
- SD, USB, DVD, and SMB network share support (modern SMB2/3 via `libsmb2` — see [Network Shares (SMB)](#network-shares-smb)), plus ZIP/7z archive loading
- Auto-detected PAL/NTSC, 16:9 widescreen correction
- Selectable video output mode including authentic 240p on Wii / GameCube
- Upscaling filters (hq2x, Scale2x, 2xBR, DDT on GameCube/Wii; ScaleFX and Sharp Bilinear on Wii U and Switch) plus scanlines
- Configurable and remappable Turbo Mode
- Adjustable screen zoom and screen position
- **Autoboot** straight into a game: with launch arguments on the [Wii](#autoboot-wii), or as [its own app](#a-game-in-its-own-app-wii-u) on the Wii U; on [Linux](#linux-steamos), pass the game's path to `snes9xgx-linux`
- Open source

---

## Installation

### All Platforms: SD Card & Folder Layout

However you load Snes9x GX, it looks for its files in a `snes9xgx` folder at the root of your storage device. Format your SD card as **FAT32** — it's the most reliable, best-tested option across all four consoles, and the one this guide assumes throughout. USB drives, DVD, and SMB network shares are also supported (see [Storage](#storage) and [Network Shares (SMB)](#network-shares-smb)), but SD is the simplest starting point and works identically on GameCube, Wii, Wii U, and Switch. (The Linux build keeps its files in your home folder instead: see [Linux (SteamOS)](#linux-steamos).)

Once you've placed the loader files for your console (below), also create these folders and drop your content in:

```text
SD:/snes9xgx/
├── roms/          ← your SNES ROMs (.smc/.sfc, or zipped/.7z)
├── saves/         ← Cartridge Saves and Snapshots
├── cheats/        ← .cht cheat files (see Cheats)
├── screenshots/   ← in-game screenshots and/or screenshot preview images
├── covers/        ← cover art preview images
└── artwork/       ← artwork preview images
```

Only `roms/` needs anything in it to get started — the rest are created automatically the first time they're needed. You can point the emulator at different load/save folders later from [Storage](#storage).

### Wii

1. Follow the **[Wii Homebrew Guide](https://wii.hacks.guide/)** if you haven't already installed the Homebrew Channel. This is a one-time setup per console.
2. Download the Wii build (`Snes9xGX-Wii.zip` above) and extract it to the root of your SD card. This adds two things:
   - `apps/snes9xgx/boot.dol` (plus its icon/meta files) — this is what the Homebrew Channel launches.
   - `snes9xgx/` — your ROMs and saves folder, per [above](#all-platforms-sd-card--folder-layout).
3. Insert the SD card, open the **Homebrew Channel**, and launch **Snes9x GX**.

Your SD card should look like this:

```text
SD:/
├── apps/
│   └── snes9xgx/
│       ├── boot.dol
│       ├── icon.png
│       └── meta.xml
└── snes9xgx/
    └── roms/
        └── ...
```

#### About the forwarder channel

A **forwarder** is a small channel installed to your Wii's actual System Menu that, when launched, simply hands off to a homebrew app on your SD card — it makes Snes9x GX show up as its own channel on the Wii Menu instead of something you dig for inside the Homebrew Channel every time.

A common point of confusion: **installing the forwarder does not copy the emulator onto the channel itself.** The forwarder is just a pointer — `boot.dol` still needs to exist at `apps/snes9xgx/boot.dol` on your SD card every time you launch it. If you update Snes9x GX later, you only need to replace that `boot.dol` (and the `snes9xgx` folder if instructed); you do **not** need to reinstall or recreate the forwarder channel itself. The forwarder only needs to be installed once, ever, per console.

To install the forwarder, use the **[official channel installer](https://github.com/dborth/snes9xgx/releases)**, on the releases page, which points to `apps/snes9xgx/boot.dol` on your SD card.

### GameCube

GameCube doesn't have anything like the Wii's Homebrew Channel sitting on the console itself — instead you boot a **loader**, a small piece of software that then launches your `.dol`. The de facto standard today is **[Swiss](https://github.com/emukidid/swiss-gc)**, a GameCube loader/multitool that can read `.dol` files straight off an SD card (via an SD Gecko or SD2SP2 adapter) and handles most other loading methods too. This README assumes Swiss.

Exactly how you get Swiss running (modchip, boot-disc exploit, Broadband Adapter, etc.) depends on your GameCube's hardware revision and what you already own — **[gc-forever.com](https://www.gc-forever.com/)** is the best community hub for GameCube homebrew and hardware guides matched to your exact setup; start there if you're not sure what applies to you.

Once Swiss is running, the **recommended setup is an SD Gecko (or SD2SP2) memory-card-slot adapter**, using the same FAT32 SD card approach as Wii/Wii U — by far the most reliable and lowest-latency option.

Snes9x GX also supports **GC Loader** and **DVD** (burned disc) loading, but be aware going in: both are noticeably rougher experiences than SD — GC Loader in particular has had more reported reliability issues in this port, and burned-disc loading is slow to start and inflexible to update. Use them only if SD Gecko/SD2SP2 genuinely isn't an option for your setup.

1. Set up Swiss (or another loader of your choice) for your GameCube — see [gc-forever.com](https://www.gc-forever.com/) for hardware-specific guides.
2. Download the GameCube build (`Snes9xGX-GameCube.zip` above) and extract it to the root of your SD card.
3. Boot Swiss, launch `snes9xgx-gc.dol` from your SD Gecko/SD2SP2, and you should land in the same file browser as the other platforms.

```text
SD:/
├── snes9xgx-gc.dol
└── snes9xgx/
    └── roms/
        └── ...
```

Note that GameCube does **not** use the `apps/` folder convention that Wii/Wii U do — the `.dol` sits at the SD card root (or wherever your loader expects it), while your ROMs/saves still live in `snes9xgx/`, same as every other platform.

### Wii U

Wii U support comes in **three genuinely different forms** — pick the one that matches what you've set up on your console:

|                     | vWii (Homebrew Channel) | vWii (VC-style injection) | Native Wii U build |
|---------------------|--------------------------|-----------------------------|----------------------|
| What it is          | The regular **Wii** build, run inside vWii | The same Wii build, launched as its own injected Virtual-Console-style channel | A dedicated Wii U (Aroma) app, `.wuhb` |
| Requires            | Homebrew Channel *inside vWii* | Homebrew Channel *inside vWii*, plus a channel built with **TeconMoon's WiiVC Injector Mod** | **Aroma** (Wii U homebrew environment) |
| CPU                 | Standard vWii clock, 1 core | **Unlocked**, faster single-core clock | Full native Wii U, **4 cores** |
| GamePad             | Not usable | Usable as an **extra controller** (buttons/sticks; with display but no touch) | **Full support** — touch, buttons, second screen |
| Output              | vWii-level, up to 480p | Same as plain vWii | Native, up to **1080p** |
| Upscaling filters   | GX-based (hq2x, Scale2x, 2xBR, DDT) | Same as plain vWii | GX2 shader-based (ScaleFX, Sharp Bilinear) |
| GC/Wii-only settings | **Full access** — Output Mode switching (NTSC/PAL/240p/etc.), Hardware Softening, and other Wii-side [Video](#video) options | Same as plain vWii | Not available — these are Wii/GameCube-specific; the native build gets ScaleFX/1080p in their place instead |
| Which download      | `Snes9xGX-Wii.zip` (Wii build) | `Snes9xGX-Wii.zip` (Wii build) | `Snes9xGX-WiiU.zip` |

If you're not sure which you want: the **native build** is the strongest experience on a console with Aroma installed — full GamePad, four cores, 1080p, and GPU-based upscaling. **VC injection** is the best you'll get out of vWii itself (unlocked CPU and a usable GamePad, at Wii-level output), and plain **Homebrew Channel vWii** is the simplest but weakest of the three.

#### Native Wii U (Aroma)

1. Follow the **[Wii U Homebrew Guide](https://wiiu.hacks.guide/)** to install **Aroma** if you haven't already. One-time setup per console.
2. Download the Wii U build (`Snes9xGX-WiiU.zip` above) and copy `snes9xgx.wuhb` to `wiiu/apps/` on your SD card, alongside your other Aroma apps. Also add the `snes9xgx/` folder from the same download to the SD card root.
3. Insert the SD card and turn on your Wii U — with Aroma installed, **Snes9x GX shows up as its own icon directly on the Wii U Menu**, right alongside your other software. No separate app store or launcher step needed; just select it and go.

```text
SD:/
├── wiiu/
│   └── apps/
│       └── snes9xgx.wuhb
└── snes9xgx/
    └── roms/
        └── ...
```

Note the extra `wiiu/` nesting compared to Wii: the native Wii U app folder is kept separate from vWii's own `apps/` folder so the two can coexist on the same SD card without colliding.

> ⚠️ **Run the latest Aroma.** This port is only tested against, and only intended to work on, whatever the current Aroma release is at the time you're reading this. We can't promise it'll behave — or even boot — on an old Aroma build or an outdated Wii U system version. If something looks wrong, updating Aroma first is the right move before reporting it.

**Recommended companions, installed through the same Wii U Homebrew Guide:**

- **[Mocha](https://github.com/wiiu-env/MochaPayload)** — an Aroma component that gives Cafe OS access to USB storage (FAT32/exFAT/NTFS). Without it, USB drives simply won't show up as a load/save option on the native build; SD still works fine either way.
- **[Bloopair](https://github.com/GaryOderNichts/Bloopair)** — lets you pair non-Nintendo Bluetooth controllers (Switch Pro Controller, Joy-Con, DualShock/DualSense, Xbox controllers, and others) to your Wii U as if they were a Wii U Pro Controller. Handy if you don't have a GamePad or Pro Controller handy. Bloopair works at the system level within the native Wii U environment and doesn't apply inside vWii.

#### vWii (Wii Homebrew Channel, inside Wii U)

1. Follow the **[Wii Homebrew Guide](https://wii.hacks.guide/)** to install the Homebrew Channel in vWii — the process runs from inside the Wii U's Wii mode and is otherwise the same as on a standalone Wii.
2. Follow the [Wii instructions](#wii) above exactly, using the same SD card — the vWii build is the Wii build.
3. Boot into vWii on your Wii U (from the Wii U Menu) and launch it from the Homebrew Channel, same as on Wii.

This is the simplest Wii U path, but it's also the most limited one: standard vWii clock speed, and no GamePad. For GamePad support and a CPU unlock without going all the way to the native build, see VC-style injection below.

One thing plain (and injected) vWii keep that the native build doesn't: full access to the Wii/GameCube-side **[Video](#video)** settings — Output Mode switching (NTSC/PAL/240p/576p/etc.) and Hardware Softening — since those are tied to the GX video hardware vWii emulates. The native build trades that for GX2-based upscaling (ScaleFX) and native 1080p output instead. See the table above.

#### vWii via VC-style injection (GamePad + unlocked CPU)

Rather than launching Snes9x GX from the Homebrew Channel every time, you can package it as its **own injected channel** using **[TeconMoon's WiiVC Injector Mod](https://github.com/Rodrigo-Matsuura/MoonWiiVCInjector/releases)**. This installs Snes9x GX as a Virtual-Console-style title in your vWii NAND rather than something launched through the Homebrew Channel, which is what unlocks the faster single-core CPU clock and lets you use the Wii U GamePad for display (without touch) and as an extra controller.

At a high level:

1. Install the Homebrew Channel in vWii first (see [vWii](#vwii-wii-homebrew-channel-inside-wii-u) above) — you'll still want it for updates and other homebrew.
2. Download and run **TeconMoon's WiiVC Injector Mod** on a PC, and choose **Wii Homebrew Injection (DOL)** as the injection type.
3. Point it at Snes9x GX's `boot.dol` (from the Wii build), and pick one of the available **GamePad Emulation** modes so the injector configures GamePad input for the resulting channel.
4. Build the injected package and install it to your Wii U's vWii NAND with the tool of your choice (the injector's own documentation covers this step, since it depends on your existing vWii setup).
5. Keep the `snes9xgx/` ROMs/saves folder on your SD card exactly as described [above](#all-platforms-sd-card--folder-layout) — the injected channel reads from the SD card the same way the Homebrew Channel version does.

Consult the injector's own documentation/thread for anything version-specific — like forwarder tooling, this is third-party software this README doesn't track closely.

---

### Switch

The Switch version is a native application that runs from the Homebrew Menu on a Switch with custom firmware (Atmosphere). It plays in both handheld and docked mode, and outputs up to **1080p**.

1. Follow the **[Switch Homebrew Guide](https://switch.hacks.guide/)** to set up custom firmware and the Homebrew Menu if you haven't already. One-time setup per console.
2. Download the Switch build (`Snes9xGX-Switch.zip` above) and copy its `switch/` folder to the root of your SD card. This puts `snes9xgx.nro` in `switch/snes9xgx/`.
3. Put your games in the `snes9xgx/` folder at the root of the SD card, as on every other version (see [All Platforms: SD Card & Folder Layout](#all-platforms-sd-card--folder-layout)).
4. Start **Snes9x GX** from the Homebrew Menu. Open the Homebrew Menu by holding **R** while starting a game ("title takeover") rather than from the Album, which gives applications far less memory.

```text
SD:/
├── switch/
│   └── snes9xgx/
│       └── snes9xgx.nro
└── snes9xgx/
    ├── settings.xml      ← created the first time you run it
    └── roms/
        └── ...
```

The app's own files all live in `snes9xgx/` on the SD card: `settings.xml`, `favorites.txt` and `recent.txt`, any [custom font](#language--custom-fonts), and the `roms/`, `saves/`, `cheats/`, `screenshots/`, `covers/` and `artwork/` folders. Nothing is written to `switch/`, so you can update Snes9x GX by replacing `snes9xgx.nro` alone.

#### Controllers

Every controller works in the menus and in games, and each kind has its own [button mapping](#button-mappings), set up so you can start playing without changing anything:

| Controller | How it works |
|---|---|
| **Pro Controller** | The full set of buttons: A/B/X/Y, D-pad, L/R, ZL/ZR, +/−, and both sticks. |
| **Joy-Con pair** (and **handheld mode**) | The same buttons and mapping as the Pro Controller. In handheld mode the console's own controls are Player 1. |
| **A single Joy-Con** (held sideways) | Its four face buttons are named by where they are: **right is A, bottom is B, top is X, left is Y**. SL and SR are **L** and **R**, and the stick moves the pointer in the menus and acts as the D-pad in games. |

Up to four players can connect at once. The **controller status bar** in the menu footer shows what is connected to each player slot, with each controller's battery level beneath it.
In a game for two or more, the arrows beside the strip open the **Players** screen, to change which player a controller is. The Wii U GamePad is always Player 1, and in a single-player game every controller is, unless you choose **SNES Controllers** from the Controller menu yourself. Changes last until another game is loaded. GameCube has neither the strip nor this screen: the port a controller is plugged into is its player.

- **The touch screen** works in the menus: tap to click, and drag to scroll (see [Controls](#controls)). In games it aims the Super Scope, Justifier and SNES Mouse where your finger is, and a tap fires the Super Scope, pulls the Justifier's trigger or presses the Mouse's left button. Dragging only aims: it never holds a button down.
- **A USB mouse** plugged into the dock moves the pointer in the menus and aims the Super Scope, Justifier and SNES Mouse in games: left click is **A**, right click is **B**, middle click is **X** (the Super Scope's middle click pauses). The touch screen takes the pointer over while it is touched, and the mouse gets it back when you move it.
- **Opening the in-game menu.** The Switch does not hand the HOME button to applications, so the in-game menu opens with **right stick left**, or **L + R + +** held together (**L + R + −** on a single left Joy-Con). You can change this under **Settings → Button Mappings → General Mappings → Menu Toggle** (see [Button Mappings](#button-mappings)).
- **Turbo Mode** is on the right stick by default; a single Joy-Con, which has no right stick, uses a click of its stick instead. You can choose another button under **Turbo Mode Button**.
- **Rumble** is a short tick in the menus; see [Menu](#menu).

#### Pressing HOME, sleep and closing the software

Pressing **HOME**, putting the console to sleep, or opening any system overlay **saves your game** (according to your [Save Mode](#save-mode)) and pauses the emulator, with the sound off, until you return. If you then choose **Close Software** from the HOME menu, nothing more is lost: the save has already been written.

Quitting Snes9x GX from its own **Exit** button returns you to the Homebrew Menu.

#### Storage

- **SD card** (FAT32 recommended). The `snes9xgx/` folder at its root is where everything lives.
- **USB drives**, up to three at once (FAT32 and exFAT), connected to the dock or to the console's USB port. They can be plugged in and removed while the app is running, and each one appears in the device list as it is mounted. See [Storage](#storage).
- **SMB network shares** over Wi-Fi or a wired adapter. The first connection brings the console's network up, which can take a few seconds. See [Network Shares (SMB)](#network-shares-smb).

#### Video

The picture is drawn at 1080p docked and 720p handheld. The **ScaleFX** and **Sharp Bilinear** upscalers and the **Scanline Overlay** are available (see [Video](#video)); the default is **Sharp Bilinear**, with **16:9** aspect ratio correction on.

### Linux (SteamOS)

The Linux build runs on SteamOS and on any Linux desktop with Vulkan. It starts fullscreen at the desktop's resolution, or in a 1280x720 window if `LIBGUI_WINDOWED=1` is set, and **F11** switches between the two.

On a Wayland desktop the app runs natively where the compositor supports the `fifo-v1` protocol (recent versions of the major desktops do), and otherwise through XWayland, which the credits show as **x11**. Both work. To force native Wayland, start it with `SDL_VIDEO_DRIVER=wayland` set; SDL avoids that by default on compositors without `fifo-v1` because performance can suffer.

1. Download the Linux build (`Snes9xGX-Linux.tar.gz` above). It is built for the current SteamOS, on 64-bit x86 (x86_64). Desktop distributions need glibc 2.41 or newer.
2. Extract it to a folder of your choice, which makes a `snes9xgx` folder. Keep the `lib/` folder next to `snes9xgx-linux`: it holds the libraries your system may not have (SDL3, Tremor and mxml).
3. Run `./snes9xgx-linux` from that folder.

- **Starting a game.** `snes9xgx-linux` opens the game list. `snes9xgx-linux /path/to/game.sfc` starts straight into that game; it must be in your home folder or on a removable drive. In Steam, add `snes9xgx-linux` as a non-Steam game and put the path in its launch options.
- **Files.** Settings are in `~/.config/snes9xgx/`. Put your ROMs in `~/Games/SNES/`. Everything else is in `~/.local/share/snes9xgx/`: `saves/`, `cheats/`, `screenshots/`, `covers/` and `artwork/`. `XDG_CONFIG_HOME` and `XDG_DATA_HOME` are honoured when they point inside your home folder. ROMs can also be kept anywhere else in your home folder: browse to them, and the folder is remembered. A removable drive (an SD card or USB drive the system has mounted under `/run/media` or `/media`) is listed as a storage device, up to three at a time, and is read for games and saves like the SD card is, using a `snes9xgx/` folder at its root (ROMs in `snes9xgx/roms/`). Snapshots are interchangeable with the other versions.
- **Controllers.** Any gamepad SDL knows works, including the Steam Input virtual gamepad. A gamepad has its own button mappings (**Gamepad**) and the keyboard keeps its default mapping. The gamepad defaults keep the SNES pad's layout: SNES A on the right face button, B on the bottom one, X on the top and Y on the left, with Select on Back and Start on Start. SDL names the face buttons by position, so the bottom button is called A on every pad. The in-game menu opens with **right stick left**, **L + R + Start**, or the **Guide** button where the system lets the game have it. On a handheld its own controls are not a player: they share Player 1 with whichever controller you plug in, so an external gamepad is always Player 1, the next ones Player 2 to 4, and the handheld's buttons still work as Player 1. Without an external gamepad they are Player 1 alone. A controller keeps its player number while it stays connected, and one plugged in later takes the lowest free number. The handheld is shown in the GamePad slot of the controller strip with the system's battery.
- **Keyboard.** Arrows move, **X** is A, **Z** is B, **Y** is X, **C** is Y, **Q** and **E** are L and R, **Shift** is Select and **Tab** is Start; **Q + E + Tab** opens the in-game menu, as do **Esc** and **F1**. In the menus **Enter** is A and **Esc** (or **Backspace**) is B.
- **Mouse.** It moves the pointer in the menus and aims the Super Scope, Justifier and SNES Mouse in games: left click is **A**, right click is **B**, middle click is **X** (the Super Scope's middle click pauses). Its speed is the same on every screen. The wheel steps through the menus.
- **Touch screen.** Works in the menus, and in games it aims the Super Scope, Justifier and SNES Mouse, as on the Wii U and Switch. In Steam's Game Mode the app has the system pass real touches through, so a tap clicks what is under your finger when you lift, and dragging scrolls.
- **Video.** The **ScaleFX** and **Sharp Bilinear** upscalers and the scanlines run on the GPU through Vulkan, as on the Wii U and Switch.
- **Network shares** are not built in: mount the share with your desktop or `/etc/fstab` and open it from your home folder.

To build it yourself, see [Building from Source](#building-linux).


---

## Autoboot (Wii)

Snes9x GX can start straight into a game, with no game list. The game is passed to the app as two launch arguments, from the Homebrew Channel or from WiiFlow:

| Argument | What to give | Example |
|---|---|---|
| 1 | The folder the ROM is in, starting with `sd:/` or `usb:/`, with no file name | `sd:/snes9xgx/roms` |
| 2 | The ROM's full file name, with its extension | `Super Game.sfc` |

Both are needed. The ROM can be uncompressed, a `.zip`, or a `.7z` (the first file in it is loaded). Give the whole file name: a partial one matches the first file that contains it.

### From the Homebrew Channel

Each channel in the Homebrew Channel is a folder in `apps/` holding a `boot.dol`, so give the game its own folder, with a copy of Snes9x GX's `boot.dol`, a `meta.xml` and, if you like, its own `icon.png`:

```text
SD:/apps/supergame/
├── boot.dol          ← copied from apps/snes9xgx/
├── meta.xml          ← with the <arguments> below
└── icon.png
```

```xml
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<app version="1">
  <name>Super Game</name>
  <short_description>Snes9x GX</short_description>
  <long_description>Super Game, started in Snes9x GX</long_description>
  <arguments>
    <arg>sd:/snes9xgx/roms</arg>
    <arg>Super Game.sfc</arg>
  </arguments>
  <ahb_access />
</app>
```

Each `<arg>` is one argument, so names with spaces need no quoting. A `&` in a name must be written `&amp;`. When you update Snes9x GX, copy the new `boot.dol` into these folders too.

### From WiiFlow

In the WiiFlow plugin `.ini` for Snes9x GX, set these two lines and leave the rest as they are:

```text
dolFile=apps/snes9xgx/boot.dol
arguments={device}:/{path}|{name}
```

The `|` separates the two arguments. A third `|{loader}` argument, found in some plugin files, is ignored. Games on a USB drive need a FAT32 partition. WiiFlow keeps its game list in a cache, so use **Reload Cache** after adding games.

### While autobooted

- The in-game menu has **Exit** in place of **Main Menu**. It returns to the loader that started the game, or to the Wii Menu if there is none; the **Exit Action** setting is not used.
- **Load Device** and **Save Device** are set to the drive named in the first argument, and saved in your settings. Saves for a game on `usb:/` therefore go to USB.
- Your usual `settings.xml`, [Save Mode](#save-mode) and button mappings apply.
- If the game cannot be loaded, Snes9x GX opens as usual.

---

## A Game in Its Own App (Wii U)

On the native Wii U build, a game can be packed together with Snes9x GX into its own `.wuhb`, with its own icon on the Wii U Menu. Starting it goes straight into the game, with no game list, and the in-game menu has **Exit** in place of **Main Menu**. (On the Wii, see [Autoboot](#autoboot-wii): the Homebrew Channel and WiiFlow pass the game as launch arguments. The Wii U has no launch arguments, so the game travels inside the app.)

The **Autoboot Kit** (`Snes9xGX-WiiU-Autoboot-Kit.zip`, on the same download page as the app) has everything needed: `snes9xgx-wiiu.rpx`, the `wuhbtool` that packs a `.wuhb`, build scripts for Windows and Linux/macOS, and step-by-step instructions in its `README.md`. In short: put the ROM in the kit's `content/` folder, run the build script, and copy the `.wuhb` to `wiiu/apps/`.

Aroma shows a `.wuhb`'s `content` folder to the app as read-only. What Snes9x GX finds there:

```text
content/
├── Super Game.sfc        the ROM (`.smc`, `.sfc`, `.swc`, `.fig`, `.bs`, or a .zip of one). The only ROM here is the game
├── autoboot.ini     optional: title =, rom =, settings =
└── settings.xml     optional: settings for this game
```

- **The Game page shows the game's name:** `title` from `autoboot.ini`, or the ROM's file name. Use `rom` if `content/` holds more than one file that could be a ROM.
- **Saves are on the SD card.** The Cartridge Save and Snapshots go in `snes9xgx/saves`, named after the ROM's file name, and [Save Mode](#save-mode) works as usual. They are shared with the full app if it is installed. A `.7z` cannot be used inside an app; a `.zip` can.
- **Settings are read-only.** The SD card's `settings.xml` applies first, then the one in `content/` over it. Changes made in the menu last until you leave; neither file is written, so a bundled game never changes the full app's settings. A `settings.xml` made by the app also holds your network share's login: trim it to what the game needs before sharing the app.
- **If the app cannot start its game** (no ROM, a name in `autoboot.ini` that is not there, a ROM that cannot be loaded), it says why and opens as usual, with the game list.

---

## Initial Setup

The first time you run Snes9x GX, it writes a new `settings.xml` next to the app (in `apps/snes9xgx/` on Wii, `wiiu/apps/snes9xgx/` on Wii U, and `snes9xgx/` on the SD card root on GameCube and Switch; in `~/.config/snes9xgx/` on Linux) to store your configuration. On launch it auto-detects your storage device and drops you straight into the [game list](#game-list) — highlight a game and press **A** to load it with default settings, or head into **Settings** first to configure things to your liking.

## Configuration

Press **A** on the **Settings** box from the main menu to open the settings screen, which is split into Button Mappings, Video, Emulation, Storage, Menu, and Network. **Reset Settings** restores everything to defaults; **Go Back** returns to the game list.

### Button Mappings

Configure the SNES Controller, Super Scope, SNES Mouse, and Justifier independently, each against whichever input devices you have connected (GameCube Controller, Wiimote, Nunchuk+Wiimote, Classic Controller, Wii U Pro Controller, Wii U GamePad; on Switch: Pro Controller, Joy-Cons (pair or handheld), a single left Joy-Con, and a single right Joy-Con; on Linux: Gamepad). Pick a controller to configure, pick the input device, then click each button in turn — Snes9x GX will prompt you to press the physical button you want assigned to it. Sensible defaults are already set for every supported input device, so you generally only need this screen if you want something different (e.g. swapped face buttons, or a controller that maps its own devices differently).

The **General Mappings** screen (reached from Button Mappings) also lets you configure:

| Option | What it does |
|---|---|
| **Turbo Mode** | On/off |
| **Turbo Mode Button** | Which button/combo triggers Turbo Mode while held (see [Turbo Mode](#turbo-mode)); the default is the right stick (a click of the stick on a single Joy-Con) |
| **Menu Toggle** | Which button/combo brings up the in-game menu. The default accepts all of them: **Home**, **right stick left**, **L + R + Start/+**, and on Wiimotes **1 + 2 + +**. Home does not exist on Switch, where the other combinations are used (a single left Joy-Con uses **L + R + −**). **ZL + ZR** can be chosen instead of the default; a controller without both, such as a single Joy-Con, keeps the default combinations |
| **Map ABXY to Right Stick** | Lets a right analog stick substitute for the face buttons |

### Video

| Setting | Options |
|---|---|
| **Output Mode** *(GameCube/Wii only)* | Automatic (recommended), NTSC (480i), Progressive (480p), PAL (50Hz), PAL (60Hz), Progressive (576p), Original (240p). Applies to the game; the menu uses the console's preferred mode |
| **Aspect Ratio** | **Stretch to Fit** fills the screen. **4:3** is the shape of a TV of the time. **4:3 (2x)** (GameCube and Wii) is 4:3 at exactly twice the console’s height, with bars all round. **Square Pixels** keeps every pixel square at full height. **Pixel Perfect** (Wii U, Switch and Linux) uses the largest whole-number scale. In Original (240p) the choices are **Original** and **Stretch to Fit** |
| **TV Shape** *(GameCube only)* | 4:3 or 16:9. Tells the emulator which TV it is drawing on; the Wii, Wii U, Switch and Linux detect it. Applies to the menu and games, and is also in Settings - Menu |
| **Bilinear Filtering** | On/Off — has no effect when Sharp Bilinear is selected as the Wii U, Switch or Linux upscaling filter, since that filter does its own filtering |
| **Hardware Softening** *(GameCube/Wii only)* | Off, Auto, Sharp, Soft |
| **Upscaling** | GameCube/Wii: None, hq2x, hq2x Soft, hq2x Bold, Scale2x, 2xBR, 2xBR-lv1, DDT · Wii U, Switch and Linux: None, ScaleFX, Sharp Bilinear |
| **Scanline Overlay** | On/Off |
| **Screen Zoom** | Adjust horizontal/vertical zoom with the left/right arrows; 100% is default |
| **Screen Position** | Nudge the output with the on-screen arrows if it isn't centered on your display |

### Emulation

| Option | Notes |
|---|---|
| **SNES Hi-Res Mode** | On by default. Enables the SNES's high-resolution (512-pixel-wide) video modes that some games use for menus or specific effects. Leave it on unless you have a specific compatibility reason to turn it off. |
| **Sprites Per-Line Limit** | On by default, matching the real SNES hardware's 34-sprite-tile-per-scanline limit — the cause of the sprite flicker/dropout some games show on real hardware. Turning it off raises the limit (128 tiles), removing that flicker at the cost of hardware accuracy. |
| **SuperFX Overclock** | Off (stock SuperFX speed) up to a much higher clock, for SuperFX-chip games (e.g. Star Fox, Yoshi's Island, Super Mario RPG) that can run faster/smoother with the chip sped up. GameCube supports a lower maximum overclock than Wii/Wii U. |
| **Audio Interpolation** | How the audio output is resampled: Gaussian (default — matches the real SNES DSP's own interpolation), Linear, Cubic, Sinc (highest quality), or None. |
| **Mute Game Audio** | Silences in-game audio without touching the Menu's Music/Sound Effects volumes. |
| **Frame Skipping** | On/Off. When on, the emulator can drop rendered frames to keep game speed and audio steady if it's struggling to keep up, rather than slowing everything down. |
| **Crosshair** | Shows an on-screen crosshair for Super Scope/Justifier light-gun aiming. |
| **Show Framerate** | Displays an on-screen FPS counter. |
| **Show Local Time** | Displays the console's clock on-screen. |

### Storage

| Option | Options |
|---|---|
| **Load Device** | SD, USB, DVD, Network, Auto |
| **Save Device** | SD, USB, Network, Auto |
| **Load Folder** | Opens an on-screen keyboard to set a custom ROM folder |
| **Save Folder** | Opens an on-screen keyboard to set a custom save folder |
| **Cheats Folder** | Opens an on-screen keyboard to set a custom cheats folder |
| **Screenshots Folder** | Opens an on-screen keyboard to set a custom screenshots folder |
| **Covers Folder** | Opens an on-screen keyboard to set a custom covers folder |
| **Artwork Folder** | Opens an on-screen keyboard to set a custom artwork folder |

On Linux the devices are **Home Folder**, **USB** (removable drives the system has mounted) and **Auto**; there is no DVD or Network choice.

Which saves are written and loaded for you automatically is set by the **Save Mode**, on the Saves screen — see [Saves](#saves).

### Menu

| Option | Options |
|---|---|
| **Exit Action** *(GameCube/Wii only)* | Return to Loader, Return to Wii Menu, Power Off. On Wii U, Switch and Linux there is nothing to choose: exiting returns to the Wii U Menu or the Homebrew Menu, or closes the app on Linux |
| **Wiimote Orientation** *(Wii and Wii U only)* | Vertical, Horizontal — only for a Wiimote with nothing plugged into it; with a Nunchuk, Classic Controller or other extension it is always vertical |
| **Music Volume** / **Sound Effects Volume** | |
| **Language** | See [Language & Custom Fonts](#language--custom-fonts) |
| **Preview Image** | See [Artwork](#artwork) |
| **Game List View** | List, Cover Flow, Grid — see [Layouts](#layouts) |
| **Rumble** | Enabled/Disabled — a short tick as you move through the menus. On Wii U, the GamePad uses a shorter, reduced-amplitude pattern than the Wiimote; on Switch it is a light tick in the controller's HD rumble; on Linux it uses the gamepad's rumble, where it has one. A tap on the touch screen gives a lighter pulse than the tick; dragging gives none |

### Language & Custom Fonts

Set the menu language under **Settings → Menu → Language**. Supported: English, Japanese, German, French, Spanish, Italian, Dutch, Chinese (Simplified), Korean, Portuguese, Brazilian Portuguese, Catalan, Turkish, and Swedish. On Wii U and Switch the menu starts in the console's own system language; on Linux it starts in English.

The built-in font only covers Latin-script languages. For **Japanese, Korean, or Chinese**, you also need to supply a matching font file yourself — this repository ships them in the [`data/fonts/extra/`](https://github.com/dborth/snes9xgx/tree/master/data/fonts/extra) folder:

| Language | Font file |
|---|---|
| Japanese | `jp.ttf` |
| Korean | `ko.ttf` |
| Chinese (Simplified) | `zh.ttf` |

Copy the matching `.ttf` into your app folder (the same folder as `settings.xml`) — `apps/snes9xgx/` on Wii, `wiiu/apps/snes9xgx/` on Wii U, `snes9xgx/` on the SD card root on Switch, or `~/.local/share/snes9xgx/` on Linux — then select that language from the menu; it switches fonts automatically once both are in place. On Wii U and Switch the app also looks in `snes9xgx/` on the SD card root.

> This works on **Wii, Wii U, Switch and Linux**. The GameCube build can't load external fonts, so Japanese/Korean/Chinese text won't render correctly there.

### Artwork

Cover art, screenshots, or general artwork can be shown on the main menu when a game is highlighted. Pick which one to display under **Settings → Menu → Preview Image**. Each image lives in its matching folder (`snes9xgx/covers`, `snes9xgx/screenshots`, `snes9xgx/artwork`) and must be a PNG named exactly the same as the ROM (e.g. `Contra III.png` for `Contra III.smc`), no larger than 640×480 and 512 KB. A file over 512 KB is not shown: larger images are slower to load, so shrink or compress it. **256×224** — the SNES's own native resolution — is the recommended size. The Cover Flow and Grid [layouts](#layouts) show the same images; a game without one gets a placeholder.

### Network Shares (SMB)

To load or save over your LAN, enter your SMB share settings under **Settings → Network**: **IP**, **Name** (the share name), **Username**, and **Password**. **Name** may also include a folder inside the share, e.g. `Roms/SNES`: the share is then used as if that folder were its root (the folder has to exist).

> 🔑 If your SMB share doesn't have a password, **leave the Password field blank** — don't type anything into it. An empty password connects as guest.

Network Shares (SMB) uses `libsmb2` on all four consoles, with the SMB dialect auto-negotiated (SMB2/3) rather than hardcoded — meaning it talks to modern Windows/Samba shares out of the box. One share can be connected at a time. The Linux build has no share support of its own: mount the share with your desktop or `/etc/fstab` and open it from your home folder.

---

## Game List

The game list loads automatically on startup and lists the contents of your `snes9xgx/roms` folder (or wherever you've pointed Load Folder — see [Storage](#storage)). Open a game — uncompressed, or zipped in a `.zip`/`.7z` archive — to load it, or open **Up One Level** to navigate.

The page is made of:

- **Mode tabs** in the header: Browse, Favorites and Recent.
- **The list**, in one of three [layouts](#layouts). A strip across its top says where you are — the open folder, or the mode — and which entry you are on (*9 of 13*).
- **The game's image** beside the list (List layout), from the folder chosen under **Settings → Menu → Preview Image**.
- **Button tips** along the bottom of the list: what the buttons of the controller you are using do. They change when you press a button on another controller, and they are only shown for buttons that make sense at that moment (a favorite can't be added to a folder).
- **Settings** at the bottom left and **Exit** at the bottom right.

### Modes

- **Browse** — your folders and games, device by device. It remembers the folder you were in.
- **Favorites** — every game you have starred, from every device, sorted by name. Games open from it like from any other folder.
- **Recent** — the last 8 games you played, newest first.

Step through the modes with the mode buttons (see [Controls](#controls)), or click a tab. Next from Recent goes to Browse. Each mode remembers its selection, and after a game or a restart the list opens in the mode you left it in.

### Layouts

- **List** — rows, eight to a page, with the game's image beside them.
- **Cover Flow** — the covers in a row, the selected one in front; folders and **Up One Level** are tiles in the row like any other entry.
- **Grid** — covers in a grid, with a scroll bar on the side.

Switch layouts with the view button (see [Controls](#controls)), by clicking one of the three icons at the top right of the list, or under **Settings → Menu → Game List View**. The layout you leave the list in is the one it opens with. Cover Flow and Grid need some memory for the covers; if there isn't enough free memory for them, the list stays in the List layout.

### Controls

| Controller | Open | Favorite | Previous / next mode | Next layout |
|---|---|---|---|---|
| GameCube controller | **A** | **Start** | **L** / **R** | **Y** |
| Wii Classic Controller, Wii U Pro Controller, Wii U GamePad | **A** | **+** | **L** / **R** | **Y** |
| Switch Pro Controller, Joy-Con pair, handheld | **A** | **+** | **L** / **R** | **Y** |
| A single right Joy-Con (sideways) | its right button (**A**) | **+** | **SL** / **SR** | its left button (**Y**) |
| A single left Joy-Con (sideways) | its right button (**A**) | its top button (**X**) | **SL** / **SR** | its left button (**Y**) |
| Wiimote | **A** | **+** | **1** / **-** | **2** |
| Wiimote with a Nunchuk | **A** | **+** | **C** / **-** | **2** |
| Wiimote held sideways | **2** | **+** | (none) / **-** | click the icons |
| DualShock 4 (Wii) | **Circle** | **Options** | **L1** / **R1** | **Square** |
| Xbox 360 controller (Wii) | **B** | **Start** | **LB** / **RB** | **X** |
| Retrode, Hornet, Mayflash and other USB pads (Wii) | **A** | **Start** | **L** / **R** | **Y** |
| SDL gamepad (Linux) | **A** (bottom button) | **Start** | **L** / **R** | top button |
| Keyboard (Linux) | **Enter** | **Tab** | **Q** / **E** | **Y** |
| USB or Linux mouse, pen tablet, Wii U GamePad, Switch or Linux touch screen | click or tap | — | click or tap a tab | click or tap the icons |

- **Up / Down** move through the list. In the List layout, **Left / Right** turn the page; in Cover Flow they move along the covers; in Grid they move in all four directions. The left analog stick moves the pointer instead.
- **-** also steps to the next mode on any controller that has it.
- A sideways Wiimote's 1 and 2 are its B and A, so they are never used for anything else on that page; with a Wiimote held sideways, change the layout with the pointer, or under Settings.
- **Touch.** A tap clicks when your finger lifts, so a swipe never clicks anything. Drag a list up or down to scroll it (a quick flick keeps it coasting, and putting a finger down stops it without clicking what is under it); in Cover Flow, drag sideways to spin the covers, and a flick sends them flying until they settle on one; in Grid, drag up or down. The settings and saves lists scroll the same way. Touch anywhere along a scroll bar to hold its handle, and drag it. A tap gives a light vibration; dragging gives none.
- A pointer, mouse, pen or touch can always click a row or cover, a tab, the layout icons, the scroll bar, **Settings** and **Exit**. **Home** exits (on Wii U it opens the Wii U menu overlay); the Switch has no Home for applications, so use **Exit**. On Linux, Home is **F1**, or the **Guide** button where the system lets the app have it.

### Favorites

Press the favorite button (**+**, **Start** on GameCube, **X** on a single left Joy-Con, which has no +) on a game in the list to add it to your favorites, and again to remove it. A favorite has a star at the right end of its row. Folders and files inside a 7z archive can't be favorites; the 7z itself can.

In **Favorites** the favorite button removes the highlighted entry. In **Recent** it adds or removes a favorite.

The lists are kept in `favorites.txt` (up to 300 favorites) and `recent.txt` next to `settings.xml`, one path per line.

## Gameplay

Press **Home** while playing to open the in-game menu (Saves, Button Mappings, Reset, Controller, Game Settings). Where a controller has no Home button — on the Switch, any controller — push the **right stick left** or hold **L + R + Start/+** instead (see **Menu Toggle** under [Button Mappings](#button-mappings)). Select **Main Menu** to return to the [game list](#game-list), or **Close** to resume play.

- **Saves** manages your Snapshots and the game's Cartridge Save, and sets the Save Mode (see [Saves](#saves)).
- **Button Mappings** opens the [button mapping](#button-mappings) screen.
- **Reset** resets the current game.
- **Controller** chooses which SNES controller is emulated: pads, the Mouse, the Super Scope or the Justifier.
- **Game Settings** has Emulation, Video, Screenshot, and Cheats (your loaded cheat codes, below).

## Saves

Snes9x GX has two kinds of saves: the **Cartridge Save**, the game's own in-game save (only applicable to games that have one), and **Snapshots**, which capture exactly where you are and let you resume later. Open **Saves** from the in-game menu (see [Gameplay](#gameplay)) to manage them. See [Importing and Exporting Cartridge Saves](#importing-and-exporting-cartridge-saves) for moving saves to or from other platforms.

### Save Mode

**Save Mode** decides what Snes9x GX saves and loads for you, without being asked. It is the button beside **Go Back** at the bottom of the Saves screen: it shows the current mode, and clicking it opens the list of three. Your choice is remembered.

- **Snapshot** (default) — Picks up exactly where you left off, as if you never turned the console off. Opening the game loads its *Auto Snapshot*, which is saved when you leave the game for good. Load an earlier Snapshot from the **Saves** screen and quit, and the game comes back there next time. If a game has no Auto Snapshot yet, its Cartridge Save is loaded instead.
- **Cartridge Save** — Like a real console: the game's own save is kept for you, and the game starts fresh each time. Opening the game loads its Cartridge Save (`.srm`), which is saved when you leave the game for good.
- **Manual** — Nothing is saved or loaded unless you do it yourself from the **Saves** screen.

**Leaving the game for good** means quitting Snes9x GX (from the game, or from the menu), the console shutting it down, or choosing another game. Only then is the autosave written. To keep your progress part-way through, **Update** the Auto Snapshot from the Saves screen (or **Save Now**, in Cartridge Save mode) and carry on playing.

### The Saves screen

- **Snapshots** fill a grid. The **Auto Snapshot** comes first: tagged *Autosave* when Save Mode is Snapshot, and *Paused* in the other modes, where it isn't updated. Next is **New Snapshot** (called **Manual Snapshot** in Snapshot mode, where saving one is optional), then the Snapshot the game was started from (tagged *Playing from*), then the rest, newest first.
- **Click a Snapshot** to Load it, replace it with your current progress, or Delete it. The Auto Snapshot can also be updated with your progress (when Save Mode is Snapshot) or deleted; its popover says it is saved when you leave the game. The *Load* row comes first on it, so reloading after a bad moment is one click.
- **The Cartridge Save** has its own card under the grid, for games that have one. In **Snapshot** mode it is only a note — the Cartridge Save is kept inside your Snapshots, so there is nothing to manage. In **Cartridge Save** mode it is tagged *Autosave*; click it to **Save Now** (write it to its file, ahead of leaving the game), or to make a backup, or to restore or delete one. In **Manual** mode you can also **Load** it into the game.
- **Games without a Cartridge Save** show only Snapshots. In Cartridge Save mode the screen says so.

## Cheats

Cheats load from `snes9xgx/cheats` in the Snes9x `.cht` file format, and must be named exactly the same as the ROM they apply to (e.g. `Super Mario World.smc` needs `Super Mario World.cht`).

## Turbo Mode

Turbo Mode roughly doubles playback speed while active. It's remappable — set which button or combo triggers it under **Settings → Button Mappings → General Mappings → Turbo Mode Button** (the default is the right stick, or a click of the stick on a single Joy-Con) — and can be disabled entirely from the same screen. Hold the assigned button to run at double speed; release it to return to normal playback.

## Importing and Exporting Cartridge Saves

Snes9x GX can load Cartridge Saves saved by Snes9x on other platforms (Mac/PC/Linux/etc.), and vice versa.

- **To import**, make sure the `.srm` file's name matches your ROM's filename (aside from the extension). Older versions named a Cartridge Save with " Auto" on the end (`Game Auto.srm`); those are renamed to `Game.srm` the next time the game is opened.
- **To export**, copy the save from your console's `snes9xgx/saves` folder over to the other platform — you may need to rename it to whatever that Snes9x build expects.

### Satellaview (BS-X)

Snes9x GX supports loading Satellaview (BS-X) games. A BS-X BIOS is optional — most BS games run without it — but if you want one, download the English, no-DRM BS-X ROM from [project.satellaview.org](https://project.satellaview.org/downloads.htm) and place it in your `snes9xgx` folder (`~/.local/share/snes9xgx/` on Linux), renamed to `BS-X.bin`.

---

## Building from Source

Snes9x GX builds for GameCube, Wii, Wii U, Switch and Linux from this one repository.

### Consoles

The toolchain
and dependencies (devkitPro, `libogc2`, `wut` or `libnx`, and `libsmb2`, `libmocha`,
`libdvm` and `libusbhsfs` built from source) are the same for every project that uses libgui,
so they are documented once in the
**[libgui Building guide](https://github.com/dborth/libgui/blob/master/doc/building.md)**.
Follow it through to the end of the dependency steps, then:

```sh
git clone https://github.com/dborth/snes9xgx.git
cd snes9xgx
make wii -j3     # Wii      -> executables/snes9xgx-wii.dol
make gc -j3      # GameCube -> executables/snes9xgx-gc.dol
make wiiu -j3    # Wii U    -> executables/snes9xgx-wiiu.wuhb
make switch -j3  # Switch   -> executables/snes9xgx-switch.nro
```

Besides the libgui dependencies, Snes9x GX also needs `mxml`. On GameCube, Wii
and Wii U that is the `ppc-mxml` package. devkitPro has no mxml package for the
Switch, so build it from source with `bash .github/scripts/build-mxml-switch.sh`.
The Switch build also needs GNU gettext (`msgfmt`) for the language files, and its
USB support comes from `libusbhsfs`; build with `NX_USB_STORAGE=0` to leave USB out.
This repository's `.github/workflows/build.yml` is a working reference for the full
build; for Switch it uses the `devkitpro/devkita64` container.

<a name="building-linux"></a>
### Linux (SteamOS and desktop)

The Linux build needs neither devkitPro nor the console libraries above. You need a C/C++ compiler, `make`, `pkg-config`, `glslangValidator`, `msgfmt`, and the development files of **SDL3 (3.2 or newer)**, FreeType, libpng, zlib, mxml (3.x) and Tremor (`libvorbisidec`) with libogg. On Ubuntu and Debian:

```sh
sudo apt install build-essential git pkg-config glslang-tools gettext libfreetype-dev libpng-dev zlib1g-dev \
                 libmxml-dev libvorbisidec-dev libogg-dev libsdl3-dev
```

If your distribution has no `libsdl3-dev` package, leave it out and build SDL3 from source as described in the [libgui Building guide](https://github.com/dborth/libgui/blob/master/doc/building.md#linux-steamos-and-desktop). Then:

```sh
git clone https://github.com/dborth/snes9xgx.git
cd snes9xgx
make linux -j3   # Linux    -> executables/snes9xgx-linux
./executables/snes9xgx-linux
```

The released Linux build is made in the Steam Linux Runtime 4.0 SDK container, with SDL3, Tremor and mxml packaged in `lib/` beside the binary.

## Credits

| Role | Credit |
|---|---|
| Coding & menu design | Tantric |
| Additional coding | michniewski |
| Menu artwork | the3seashells |
| Menu sound | Peter de Man |
| Extra coding | Zopenko, Burnt Lasagna, Askot, bladeoner |
| Snes9x GX GameCube | SoftDev, crunchy2, eke-eke, others |
| Snes9x | Snes9x Team |
| libogc / devkitPPC | shagkur & WinterMute |

## Links

- [Snes9x GX Project Page](https://github.com/dborth/snes9xgx)
- [Wii Homebrew Guide](https://wii.hacks.guide/)
- [Wii U Homebrew Guide](https://wiiu.hacks.guide/)
- [Switch Homebrew Guide](https://switch.hacks.guide/)
- [gc-forever.com — GameCube homebrew/hardware hub](https://www.gc-forever.com/)
- [Swiss](https://github.com/emukidid/swiss-gc) — the recommended GameCube loader
- [TeconMoon's WiiVC Injector Mod](https://github.com/Rodrigo-Matsuura/MoonWiiVCInjector/releases)
- [Mocha](https://github.com/wiiu-env/MochaPayload) — USB storage access for the native Wii U build
- [Bloopair](https://github.com/GaryOderNichts/Bloopair) — Bluetooth controller pairing for the native Wii U build
- [Change History (CHANGELOG.md)](CHANGELOG.md)
