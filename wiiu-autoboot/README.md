# Snes9x GX Wii U: a game in its own app

This kit turns one SNES game into its own Wii U app: a single `.wuhb` that holds Snes9x GX **and** the game, with its own icon on the Wii U Menu. Start it and it goes straight into the game. There is no game list: the pause menu has **Exit** where it would have **Main Menu**.

You need the game's ROM, and the right to share it if you give the app to anyone. Nothing here installs anything on the console: the finished `.wuhb` is copied to the SD card like any other Aroma app.

## What is in this folder

| | |
|---|---|
| `snes9xgx-wiiu.rpx` | Snes9x GX itself |
| `content/` | **Your game.** Everything in it ends up inside the `.wuhb` |
| `content/autoboot.ini` | Optional: the name the Game page shows, and which file is the ROM |
| `meta/` | The icon and the two splash screens (in the download) |
| `build.sh`, `build.bat` | Build the `.wuhb` (Linux and macOS, Windows) |
| `tools/` | `wuhbtool`, which packs the `.wuhb` (see `tools/README.txt`) |

## Make your app

1. **Add your game.** Copy the ROM (`.smc`, `.sfc`, `.swc`, `.fig`, `.bs` or a `.zip` of one) into `content/`. If it is the only ROM there, that is all Snes9x GX needs to know.
2. **Name it on the Game page (optional).** Without `autoboot.ini` the page shows the ROM's file name. To show something nicer, remove the `#` in front of `title` in `content/autoboot.ini` and set it. If `content/` holds more than one file that could be a ROM, set `rom` too.
3. **Name the app.** Open `build.sh` or `build.bat` and change the name, the author and the output file name at the top. Replace the pictures in `meta/` to change the icon (128x128) and the splash screens (1280x720 for the TV, 854x480 for the GamePad).
4. **Build it:** run `build.bat` (Windows) or `sh build.sh` (Linux, macOS), and copy the `.wuhb` it makes to `wiiu/apps/` on the SD card.

## Good to know

- **Saves are on the SD card, not in the app.** The `.wuhb` is read-only. The Cartridge Save and Snapshots go where Snes9x GX keeps them for any game, in `snes9xgx/saves` on the SD card, named after the ROM's file name, and **Save Mode** works as usual. If the full Snes9x GX app is installed, the two share them. Keep the ROM's file name the same in later versions of your app, or the saves will not be found. Rename the ROM and the saves start fresh.
- **Settings.** The SD card's `settings.xml` (from the full app, if it is installed) applies first. A `settings.xml` in `content/` applies over it, so it only needs what is different for this game. Changes made in the menu last until you leave the game; they are not written anywhere, and the SD card's own `settings.xml` is never changed by a bundled game. To set controls and video, set them up in the full app, then copy its `settings.xml` into `content/`.
- **Trim `settings.xml` before you share the app.** A `settings.xml` saved by Snes9x GX also holds the settings of your **network share, including its user name and password**, and folder and device choices from your own console. Open it in a text editor and delete everything but the settings you want. Leaving a setting out is fine: it stays as it was.
- **Archives.** A `.zip` works. A `.7z` does not, inside an app: unpack it first.
- **One game per app.** Several ROMs in `content/` are not a game list: name the one to start with `rom` in `autoboot.ini`.
- **If something is wrong,** the app says what at the start (no ROM, a `rom` or `settings` name that is not in the app, a ROM it cannot load) and then opens Snes9x GX as usual, with its game list.
- **Needs Aroma,** like Snes9x GX itself. A bare `.rpx` has no content, so start the `.wuhb`.
