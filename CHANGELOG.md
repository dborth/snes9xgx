# Snes9x GX Changelog

All notable changes to Snes9x GX are recorded here, newest first. For the current features and setup instructions, see [README.md](README.md).

## Unreleased
* **Light guns and the SNES Mouse can be mapped on any controller.** Button Mappings offered only the Wiimote and GameCube controller for the Super Scope, Justifier and Mouse; it now offers every controller the pad does, including the Wii U GamePad and Pro Controller
* Fixed **Reset** on a light gun or Mouse also resetting every other controller’s buttons for it
* Wii / Wii U: fixed the **Nunchuk + Wiimote** mapping using only C and Z, with the Wiimote’s buttons following the mapping for a Wiimote on its own. With a Nunchuk plugged in, both halves now follow the Nunchuk mapping, so the default buttons differ from before
* **Aspect Ratio** replaces Aspect Ratio Correction, with choices named for what you see: **Stretch to Fit**, **4:3**, **Square Pixels** (new) and **Pixel Perfect** (Wii U, Switch and Linux)
* GameCube / Wii: **4:3 (2x)** replaces 16:9 (Fixed Pixel Ratio), drawing 4:3 at exactly twice the console’s height. Saved settings carry over
* **4:3** is now exactly 4:3. On Wii U, Switch and Linux the picture is about 7% narrower than the old 16:9 setting
* GameCube has a new **TV Shape** setting for widescreen TVs
* Fixed uneven gaps between the bars of the controller battery icons, on TVs most of all
* **The right controller for each game, automatically.** Loading a game plugs in the Super Scope, Justifier, SNES Mouse or Multitap it takes, when the game is in the built-in list, and the Players screen shows only the places it has. **Automatic** in the Controller menu shows the choice; picking another lasts until a game is loaded again. Choosing SNES Controllers or a mouse in both ports yourself gives a second player a place, even in a game the list has as single-player
* With the SNES Mouse in port 2, one player now works both the mouse and the pad. Without a pointer, the left stick moves the mouse and the D-pad stays with the pad
* **Players** screen in the in-game menu, replacing the one-controller-at-a-time player mapping windows. In a game for two or more, arrows beside the controller strip open one screen where each controller moves between players, and two controllers swap rather than doubling up. The Wii U GamePad is always Player 1. In a single-player game every controller is Player 1. The strip no longer has P1 to P4 labels
* Player assignments now start over each time a game is loaded, and fast forward follows Player 1
* The Controller setting now starts over at the default each time a game is loaded
* Fixed the Mouse, Super Scope and Justifier cursor being read from the wrong controller after players were reassigned
* GameCube: the pointer the left stick moves in the menus is now drawn. It was there but invisible, so the selection seemed to disappear
* Left and Right now step through everything on a screen such as the in-game menu, in reading order and wrapping round, instead of jumping between rows and stopping short
* A D-pad press now puts the left stick's pointer away at once, instead of appearing to do nothing for a few seconds
* Fixed the buttons under the in-game menu's tiles crowding each other when one is selected
* The menu pointers take about a quarter of the memory they did
* Fixed a mouse or Justifier button staying held when its player's controller went away mid-game
* The Players screen is translated, and Italian no longer labels SNES Controllers (2) as (4)
* Fixed longer translations being cut off or overlapping in the Controller menu, the button chooser and the Button Mappings heading
* GameCube: the picture is now as wide on screen as on the Wii, with narrower borders at the sides
* GameCube / Wii: **Output Mode** now applies only to the game. The menu always uses the console’s preferred video mode
* GameCube: **TV Shape** also applies to the menu, and is in **Settings - Menu** as well as the game’s video settings
* Fixed a button staying enlarged when the D-pad moved the highlight off it after a pointer had been over it

## 5.1.0 - December 24, 2026
* **Nintendo Switch.** A native build for Switch, run from the Homebrew Menu, with the menus, sound, picture, storage (SD, USB, SMB) and touch screen working, plus the **ScaleFX** and **Sharp Bilinear** upscalers and scanlines. Pro Controller, Joy-Con pairs, handheld mode and a single sideways Joy-Con each have their own button mappings. Controller battery levels show in the menu's controller status bar. A USB mouse moves the pointer in the menus and aims the Super Scope, Justifier and SNES Mouse. See [README.md](https://github.com/dborth/snes9xgx#switch).
* **SteamOS and Linux.** A native build for SteamOS and desktop Linux, on SDL3 with Vulkan (SDL_GPU): `make -f Makefile.linux`. Menus, sound, saves, cheats, the game list and touch work as on the other versions, with the **ScaleFX** and **Sharp Bilinear** upscalers plus scanlines. Any SDL gamepad has its own button mappings, as does the keyboard, the mouse moves the pointer and aims the Super Scope, Justifier and SNES Mouse, and `snes9xgx-linux game.sfc` starts straight into a game. A handheld's own controls share Player 1 with an external gamepad instead of taking a player of their own. In Game Mode the touch screen scrolls and taps like a finger, and the mouse wheel steps through the menus. ROMs go in `~/Games/SNES/`, and removable drives the system has mounted are listed as storage. Network shares are left to the operating system. See [README.md](https://github.com/dborth/snes9xgx#linux-steamos).
* **True widescreen menus.** On a 16:9 screen the menus use the full width instead of being stretched from 4:3, and text, shapes and artwork keep their proportions. GameCube menus are laid out for 4:3
* **Touch screen.** On the Wii U GamePad and the Switch, a tap now clicks when your finger lifts instead of when it lands, so a swipe never clicks anything, and dragging scrolls: the game list, the settings and saves screens, the Grid, and Cover Flow, which spins with your finger and keeps going when you flick it, then settles on a cover. Touch anywhere along a scroll bar to hold its handle. A tap gives a light vibration and dragging gives none. In games, touch aims the Super Scope, Justifier and SNES Mouse wherever your finger is, and a tap fires, pulls the trigger or left-clicks; on the Wii U, touching the GamePad no longer presses a button in games.
* **Clearer menu text.** A new font that is easier to read at small sizes, drawn with its hinting and placed to a third of a pixel
* **Network shares** can point at a folder inside the share: enter `Roms/SNES` as the share name and that folder is used as if it were the top of the share
* **On-screen keyboard:** text too long for the field now shows its end, where you are typing, and Backspace removes whole characters such as accented letters
* Refreshed button icons and menu styling
* Fixed a card on the Saves screen vibrating when two pointers are on screen
* Wii U: cover art, screenshots, artwork and save thumbnails are no longer stretched horizontally
* Fixed light fringes around the edges of the pointer and other images when they are scaled or rotated, most visible on the Wii in widescreen

## 5.0.7 - December 15, 2026
* **New game list.** A header with mode tabs, a strip on the list that says where you are, the game's image beside it, and a row of button tips under it that shows the buttons of the controller you are using - GameCube, Wiimote, Nunchuk, Classic, Pro, GamePad, DualShock 4, Xbox 360 or another USB pad - and changes when you pick up another one
* **Game list modes: Browse | Favorites | Recent.** Click a tab, or step through them with the mode buttons: L / R, 1 / - on a Wiimote, C / - with a Nunchuk. **Browse** is your folders and games, and remembers the folder. **Favorites** collects every starred game, from every device, A to Z. **Recent** shows the last 8 games you played, newest first. Each mode remembers its place, and the list reopens in the mode you left it in
* **Favorites.** Press + (Start on GameCube) on a game to mark it with a star (thanks TeleTubby666!)
* **Three game list layouts: List, Cover Flow and Grid.** Cover Flow (in 3D) and Grid show the game's image as covers, with folders as tiles. Pick one under **Settings -> Menu -> Game List View**, with the icons at the top right of the list, or with the view button (Y, or 2 on a Wiimote).
* **Buttons per controller.** Each controller has its own buttons for the modes, the layout and favorites, and a Wiimote held sideways never uses its 1 and 2 (they are its B and A) for them. A mouse, pen or touch needs none: the tabs and layout icons can be clicked
* **A game in its own Wii U app.** Pack a ROM and Snes9x GX into one `.wuhb` (the new Autoboot Kit has the tools and instructions) and it starts straight into the game, with an **Exit** button instead of **Main Menu** and no game list. The game's name, and optional settings, come from `autoboot.ini` and `settings.xml` beside the ROM. Saves go to the SD card as for any game
* Fixed MSU1 stutters
* Fixed ZIP file loading failures (from archives created from some tools), and ZIP load errors are now reported consistently
* Exiting no longer hangs if a background thread is stuck
* GameCube/Wii: if audio falls behind, you now hear a brief silence while it catches up, not old sound repeated
* Fixed a ROM with the same name as the `.7z` it is in showing as a blank row
* Fixed a timing problem that could upset the file list on the Saves screen
* Fixed uneven letter spacing in menu text
* Translated text on the Saves screen now shrinks to fit
* Updated translations

## 5.0.6 - November 18, 2026

* Fixed games running about 3% slow on PAL (576i) 50Hz output when playing an NTSC game
* **USB pen tablet support** on Wii. The pen moves the pointer and aims the Super Scope, Justifier and SNES Mouse, using the USB mouse's button mapping
* Fixed some potential startup crash causes
* Updated translations
* Wii U - ignore unmountable drives, improve handling of blocked threads
* Other minor fixes and enhancements

## 5.0.5 - November 3, 2026
* **USB mouse support** on Wii and Wii U. The mouse moves the pointer in the menus and aims the Super Scope, Justifier and SNES Mouse
* **The left analog stick now moves the pointer in the menus**, on every controller, like a mouse. It no longer also steps through the buttons; the D-pad still does
* **A Wiimote with anything plugged into it is now always vertical in the menus**, and its buttons and IR pointer work alongside the extension (a Nunchuk on Wii and a Classic Controller on both Wii and Wii U previously lost them)
* **Redesigned Button Mappings screen.** One screen now replaces the separate controller and button screens, showing each button on a drawing of the controller and letting you choose a button by pressing it or from a list.
* **Redesigned Saves screen.** The Save, Load and Delete buttons are now a single **Saves** button. Snapshots fill a grid, with the game's **Cartridge Save** (shown only for games that have one) in its own card beneath. Choosing a card opens a small popover of what can be done with it; the save file's backups are listed from its popover. The Auto Load, Auto Save and Append Auto settings are replaced by a single **Save Mode**: **Snapshot** (the default), **Cartridge Save**, or **Manual**.
* **Redesigned in-game menu.** **Button Mappings** and the **Controller** choice have moved from Game Settings to the in-game menu's front page. The controller is now chosen from a popover beside its chip
* Xbox 360, DS4 and generic USB controllers (Retrode, Hornet, and Mayflash) all now have explicit mappings instead of using the GameCube controller mappings, and appear automatically in the Button Mappings area when connected
* **Renamed to match what they are.** SRAM and RAM saves are now called **Cartridge Saves**, and save states are called **Snapshots**, throughout the menus, messages and documentation
* **Files are named the same way for everyone.** A Snapshot's auto slot is always `<game> Auto.frz`, and a Cartridge Save is always `<game>.srm`, never with Auto on the end. Files named the old way are renamed the next time the game is opened (if both exist, the newer is kept as the Cartridge Save and the other as a backup)
* **Removed** the Auto Load, Auto Save, Append Auto to .SAV Files and Hide SRAM Saving settings. The Cartridge Save is always shown in the Saves screen for games that have one

## 5.0.4 - October 20, 2026
* **New menu look!** The menus have been rebuilt with a fresh, modern style: a deeper blue header and footer, cleaner rounded buttons with soft shadows, a redesigned game list with a slimmer scrollbar and a clear highlight on the selected entry, new prompt windows, and more. The menu graphics are now drawn procedurally by the renderer instead of being loaded from PNG images, so they stay sharp at any output resolution
* **New controller status bar** in the menu footer, replacing the Wiimote battery icons. Each of the four player slots (P1-P4) now shows the type of controller connected (Wiimote, GameCube controller, etc.), with the battery level shown for Wiimote controllers and the Gamepad. Empty slots appear dimmed
* Wii U: Japanese/Korean/Chinese fonts are now also found in `snes9xgx/` or `wiiu/apps/snes9xgx/` on the SD card even before settings have been saved, and stay crisp at 1080p
* Wii U: fix texture reuse causing cover art issues with varying image sizes
* Wii U: fix calculations for fixed pixel ratio
* Wii U: fix garbled Japanese file and folder names in the game list and game menu. The Wii U returns non-ASCII names as Shift-JIS (CP932) rather than UTF-8, so they are now converted for display (file access still uses the original name)
* Wii U: the menu now defaults to the Wii U system language
* Wii - fixed some libsmb2 issues preventing network shares from working (thanks TeleTubby666!)
* Fixed the default language not being applied at startup
* Fixed a mode 7 core regression introduced in 5.0.3 from upstream Snes9x

## 5.0.3 - October 1, 2026
* **Native Wii U release!** Snes9x GX now runs natively on the Wii U as its own app, with its own icon on the Wii U Menu. Requires [Aroma](https://wiiu.hacks.guide/) - run the latest Aroma release and launch the `.wuhb` directly from it
  * Output up to 1080p, with a new GPU-powered **ScaleFX** upscaler shader and a **Sharp Bilinear** shader, plus a scanline shader
  * Crisp, upscaled menus with sharper text and HD artwork
  * Full **Wii U GamePad** support - touch screen, buttons, and rumble - alongside Wiimote, Nunchuk, Classic Controller, and Wii U Pro Controller
  * Correct 16:9 aspect ratio handling, with Wii U aspect ratio handling
  * SD card plus up to 3 USB drives at once, with hotplug. USB supports FAT32, exFAT, and NTFS (requires [Mocha](https://github.com/wiiu-env/MochaPayload), an optional Aroma component)
  * Press the HOME button to open the Wii U menu overlay. In game, HOME still opens the app menu.
  * Sound plays on both the TV and the GamePad
  * Recommended: install [Bloopair](https://github.com/GaryOderNichts/Bloopair) to pair Bluetooth controllers (Switch Pro, Joy-Con, DualShock/DualSense, Xbox, and more) as if they were a Wii U Pro Controller
* Network shares now use libsmb2 (replacing the old SMB code) for modern SMB2/3 server support, on GameCube, Wii, and Wii U.
* Wii: added support for multiple USB devices at once, with proper hotplug. Only devices that are actually mounted appear in the device list
* GameCube: added hotplug support for SD Gecko and SD2SP2 - devices can now be inserted and removed while the app is running
* Reworked and simplified the video settings, and added a new Emulation menu:
  * Video options are now: Output Mode, Aspect Ratio Correction, Bilinear Filtering, Hardware Softening (GameCube/Wii), Upscaling, Scanline Overlay, Screen Zoom, and Screen Position
  * Scanlines are now an independent overlay that can be combined with any upscaling filter, replacing the old "TV Mode" filter
  * Hi-Res Mode, Sprite Limit, SuperFX Overclock, Audio Interpolation, Mute Game Audio, Frame Skipping, Crosshair, Show Framerate, and Show Local Time are grouped in the new Emulation menu (replacing the separate Audio menu)
  * Added a new "16:9 (Fixed Pixel Ratio)" aspect ratio option
* Note: due to renaming, settings will all be reset upon first load
* Menu rumble is gentler
* Snes9x emulation fixes: SA-1 memory mapping and RAM access fixes, IRQ timing fix, and a Mode 7 fix for visible glitches in games that change Mode 7 registers mid-scanline. Backported additional upstream Snes9x fixes
* Fixed ROMs with an invalid size byte in their header (such as the leaked Project Dream prototype) being mapped differently on PowerPC, which caused a black screen
* Added wired DualShock 4 (PS4) controller support (AlexVila0204)
* Wii: probe USB once for all controller drivers, fix hot-plug bugs for USB controllers
* GameCube: improve analog stick handling in menu
* Fixed cheats from a cheat file not all starting disabled - they now all start off until you turn them on
* Korean translation updated

## 5.0.2 — August 11, 2026
* Switched to RGB555 for better color accuracy
* Fixed bug during preference loading
* Improved memory management
* Fixed crash when loading broken PNGs
* Compiled with latest devkitPPC/libogc2

## 5.0.1 — July 24, 2026
* Fixed static in audio on turbo mode
* Reverted some build changes - they actually made the emulator measurably slower
* Fixed crashes on GameCube

## 5.0.0 — July 6, 2026
* Completely rewritten filters hq2x, Scale2x, 2xBR, DDT with improved performance
* Replaced scanlines filter with a rewritten GX/TEV powered one
* Significantly improved video rendering performance
* Rewritten audio code with a hysteretic dynamic-rate controller
* Refactored/improved synchronization and frameskip handling
* Significantly reduced input lag by moving input polling to exactly when Snes9x polls (at vblank) instead of after each frame
* Replaced C texture generation with optimized PPC ASM
* New blur effect when pausing a game
* Improved widescreen experience by removing the pillarbox (only letterboxed)
* Reworked save/load device and preferences logic
* Fixed crash when removing devices (eg: SD/USB)
* Fixed flashes/artifacts/colors when switching video modes
* Streamlined/enhanced build
* General performance enhancements
* Other general enhancements
* Compiled with latest devkitPPC/libogc2

## 4.5.8 — April 13, 2026
* Compiled with latest devkitPPC/libogc2

## 4.5.7 — July 30, 2025
* Added GC Loader support (mrysav)
* Compiled with latest devkitPPC/libogc2

## 4.5.6 — May 18, 2025
* Compiled with latest devkitPPC/libogc2
* Added support for the Mayflash MF105 adapter (thanks Tyler Sanders!)
* Improved PAL behaviour
* Added upstream SRAM/ExtHiROM fixes from Snes9x

## 4.5.5 — March 30, 2024
* Added 2xBR, 2xBR-lv1 and DDT video filters (Hyllian)
* Compiled with latest devkitPPC/libogc
* Added Swedish translation (IsakTheHacker)
* Updated translations

## 4.5.4 — July 31, 2023
* Compiled with latest devkitPPC/libogc
* Updated to newer Snes9x (bladeoner)
* Switch to chosen video mode on first load if not automatic
* Added frameskip option and added PAL 576p support (Tanooki16)
* Added SNES Hi-Res Mode ON/OFF and Sprite Limit ON/OFF (Tanooki16)
* Disabled peripheral devices by default if not selected in controller settings (Tanooki16)
* Added support for BML-format .cht files and text scrolling for cheat names (InfiniteBlueGX)
* Added a B/1 button press to cancel the button remapping prompt (InfiniteBlueGX)
* Fixed default game selection menu "jump" upon startup w/classic controller (InfiniteBlueGX)
* Fixed a crash when selecting Cancel after removing an SD/USB device and re-opening the app (InfiniteBlueGX)
* Added option to mute game audio (InfiniteBlueGX)
* Added 1+2+Plus menu toggle option for Wiimote (InfiniteBlueGX)
* Added new controller configuration options for the SNES Mouse (InfiniteBlueGX)
* Added option to choose which button/combo is used to toggle the menu (InfiniteBlueGX)
* Added option to remap the ABXY buttons to the right analog stick (InfiniteBlueGX)

## 4.5.3 — June 15, 2022
* Compiled with latest devkitPPC/libogc
* Updated to latest Snes9x (bladeoner)
* Added "Enable Turbo Mode" toggle to the Video Settings menu (based on InfiniteBlueGX's code)
* Updated translations
* Improved forwarder support
* Added ability to use "Original" render mode in 480p configurations (niuus)
* Added new speeds for Super FX overclocking (niuus)
* Added a toggle to hide/show the SRAM save button in the save menu UI (saulfabregwiivc)
* Added Scale2x video filter and rename Scanlines filter (thanks Tanooki16!)
* Adjusted scanline filter (Thanks Tanooki16!)

## 4.5.2 — March 23, 2021
* Added support for Mayflash PC044 2-port SNES USB adapter (thanks EthanArmbrust!)
* Added L+R+START for back to menu for Wii Classic Controller
* Updated French translation (thanks Tanooki16!)
* Fixed issue with displaying screenshots

## 4.5.1 — February 6, 2021
* Fixed SD2SP2 / SD gecko issues (again)

## 4.5.0 — January 31, 2021
* Fixed SD2SP2 issues
* Changed max game image dimensions to 640x480 to support screenshots
* Fixed .bs files not appearing

## 4.4.9 — January 18, 2021
* Compiled with latest devkitPPC/libogc
* Added ability to change the player mapped to a connected controller
* Corrected aspect ratio by changing viWidth to 644 (vaguerant)
* Significant memory usage reductions (fonts and loading cover images)
* Other minor fixes

## 4.4.8 — June 29, 2020
* Compiled with latest devkitPPC/libogc
* Fixed graphical glitches on GameCube port
* Translation updates
* Added Wii U vWii Channel, widescreen patch, and now reports console/CPU speed
* Upstream updates for Snes9x
* BS-X rom is now optional. If missing, will load directly into the game
* Other minor fixes

## 4.4.7 — March 4, 2020
* Fixed 3rd party controllers (again)
* Fixed GameCube version issues with SD2SP2

## 4.4.6 — February 16, 2020
* Fixed box art not working on GameCube
* Fixed some 3rd party controllers with invalid calibration data

## 4.4.5 — February 1, 2020
* Disable ROM information display by default
* Updates from Snes9x
* Added support for serial port 2 (SP2 / SD2SP2) on Gamecube
* Xbox 360/Hornet controller support
* Compiled with latest libraries

## 4.4.4 — October 13, 2019
* Added retrode support (thanks revvv!)
* Added L+R+START trigger to go back to emulator
* Added option to show local time
* Fixed buttons for all SNES peripherals (thanks niuus!)
* Fixed bg_preview image (thanks Tanooki16!)
* Fixed ZL button mapping for Wii U GamePad
* Fixed SuperFX2 Core Speed (Yoshi's Island was running too fast)
* Fixed Dragon Ball Z Hyper Dimension black screen
* Reduce compile time by unmacro Tile file

## 4.4.3 — April 13, 2019
* Game-specific fixes (Chou Aniki, Rendering Rangers R2, Tenshi no Uta, Circuit USA)
* Increased maximum cheats to 150
* Fixed BPS patch support
* Snes9x drawing optimization (3-4% speed boost)
* Updated to latest upstream Snes9x
* Updated spanish translation (thanks Psycho RFG)
* Fixed preview image not displaying on GameCube
* Added option to not append Auto to save filenames
* Fixed crash when used as wiiflow plugin
* Fixed crash on launch when using network shares
* Fixed issues with on-screen keyboard
* Updated Korean translation

## 4.4.2 — January 25, 2019
* Fixed Wii U GamePad support
* Added ability to load external fonts and activated Japanese/Korean
  translations. Simply put the ko.ttf or jp.ttf in the app directory
* Added ability to customize background music. Simply put a bg_music.ogg
  in the app directory
* Updated to latest upstream Snes9x
* Added speed hacks for Super Mario RPG and Kirby's Dreamland 3
* Added ability to change preview image source with + button (thanks Zalo!)

## 4.4.1 — January 4, 2019
* Fixed controllers with no analog sticks
* Fixed GameCube build

## 4.4.0 — December 23, 2018
* Updated core to 1.58
* Improved WiiFlow integration
* Added Wii U GamePad support (thanks Fix94!)
* Added setting to change sound interpolation
* Fixed mangled image when switching between HQ2x and scanlines filters
* Added BS-X BIOS loading
* Fixed Tengai Mekyou Zero black screen
* Fixed Chou Aniki black screen
* APU Hacks for 1.58 core to fix Earthworm Jim 2
* Adjusted SA1 settings to fix Super Mario RPG slowdowns with 1.58 core

## 4.3.9 — August 24, 2018
* Revert core completely back to Snes9x 1.52
* Rewritten audio handling
* Fix tinny audio issue when going from the game to the menu and back
* Fixed random in-game crashes
* Fixed sound issues from turbo mode

## 4.3.8 — August 16, 2018
* Partially update core to 1.56 (with less accurate but faster Blargg audio core)
* Improved audio synchronization with dynamic rate control - fixes audio crackles
* Memory optimizations to free up more MEM1 for Snes9x
* Disable multi pixel format support for a speed boost
* Add soft and sharp video filtering options
* Add MSU1 support (thanks qwertymodo!)
* Add BPS soft-patching support (thanks qwertymodo!)
* Allow loader to pass two arguments instead of three (libertyernie)
* Backport some MSU1 fixes from snes9x
* Fix a few potential crashes caused by the GUI
* Compiled with latest libOGC/devkitPPC
* Removed update check completely
* Compilation fixes for DevkitPPC/Gamecube/Linux

## 4.3.7 — December 9, 2016
* Hide saving dialog that pops up briefly when returning from a game

## 4.3.6 — September 12, 2016
* Added the delete save file (SRAM / Snapshot) option
* Changed the box colors for the SRAM and Snapshots files to match the color scheme of the emu GUI
* Change the "Power off Wii" exit option to completely turn off the wii, ignoring the WC24 settings
* Updated emulator credits
* Added an option to switch between screenshots, covers, or artworks images,
  with their respectively named folders inside /snes9xgx at the device's root.
  You can set which one to show, by going to Settings > Menu > Preview Image.
  The .PNG image file needs to have the same name as the ROM (e.g.: Contra III.png)

## 4.3.5 — February 06, 2016
* Added Fix94 wiiflow plugin mode
* Removed sound from GUI and now gets better perfomance/FPS on games like
  Yoshi's Island and Kirby Dream Land 3.

## 4.3.4 — February 2, 2016
* Fixed screenshot image dimensions
* Fixed screenshot option, it no longer creates an additional "dummy" file
* Fixed performance issues, reverted to previous vsync method
* Removed automatic download of newer versions by Burnt Lasagna.
* Compiled with devkitPPC r26
  Note: If compiled with devkitPPC r27 some games, like Final Fantasy III
	and Chrono Trigger would crash on a battle

## 4.3.3 — September 3, 2015 - July 7, 2015
* Added Cebolleto's preview image support
* Added WiiUPro controller support
* Added a Scanline filter option
* Increase preview image size and reduce game list width
* Added a background to the preview image
* Added a Screenshot button
* Added a "WiiuPro" button on the button mapping menu
* Fixed the inverted color button selection that was in some option windows

## 4.3.2 — November 9, 2012
* Fixed lag with GameCube controllers

## 4.3.1 — July 7, 2012
* Fixed PAL support

## 4.3.0 — July 6, 2012
* Support for newer Wiimotes
* Fixed screen flicker when going back to menu
* Improved L/R buttons for GameCube - trigger button press when 50%+ depressed
* Improved controller behavior - allow two directions to be pressed simultaneously
* Timing changes
* Compiled with devkitPPC r26 and libogc 1.8.11

## 4.2.9 — January 14, 2012
* More accurate pixel scaling (thanks eke-eke!)
* Other minor changes

## 4.2.8 — May 15, 2011
* Ported a few upstream game fixes for: Mutant Chronicles - Doom Troopers,
  Porky Pig's Haunted Holiday, Big Sky Trooper, and Mechwarrior 3050 / Battle
  Tech 3050
* Added Turkish translation

## 4.2.7 — March 23, 2011
* Fixed browser regressions with stability and speed
* Reverted zones' changes to IRQ and SA-1 - these caused a performance hit

## 4.2.6 — March 19, 2011
* Improved game compatibility (updated core to latest Snes9x)
* Fixed issue with cheats not persisting
* Improved USB and controller compatibility (recompiled with latest libogc)
* Enabled SMB on GameCube (thanks Extrems!)
* Added Catalan translation
* Translation updates

## 4.2.5 — October 7, 2010
* Sync with upstream SVN - fixes a few specific game issues
* Fixed "blank listing" issue for SMB
* Improved USB compatibility and speed
* Added Portuguese and Brazilian Portuguese translations
* Other minor changes

## 4.2.4 — August 14, 2010
* IOS 202 support removed
* USB 2.0 support via IOS 58 added - requires that IOS58 be pre-installed
* DVD support via AHBPROT - requires latest HBC

## 4.2.3 — July 22, 2010
* Fixed broken auto-update

## 4.2.2 — July 20, 2010
* Reverted USB2 changes
* Fixed return-to-menu crash with Filtered mode

## 4.2.1 — July 14, 2010
* Improved audio timing
* Fixed 16:9 correction in Original mode
* Ability to use both USB ports (requires updated IOS 202 - WARNING: older
  versions of IOS 202 are NO LONGER supported)
* Fixed issue with IPS patch files
* Hide non-ROM files
* Other minor improvements

## 4.2.0 — June 20, 2010
* Fixed incorrect aspect ratio issue
* Fixed choppy framerate issue
* Fixed IPS/UPS patching
* USB improvements
* GameCube improvements - audio, SD Gecko, show thumbnails for saves
* Other minor changes

## 4.1.9 — May 19, 2010
* DVD support fixed
* Fixed some cheats issues
* Fixed some potential hangs when returning to menu
* Video/audio code changes
* Fixed scrolling text bug
* Other minor changes

## 4.1.8 — April 9, 2010
* Fix auto-save bug

## 4.1.7 — April 9, 2010
* Freezing issue fixed
* Core timing fixes, should solve some problems with some games
* Most 3rd party controllers should work now (you're welcome!)
* 7z crash fixed
* GameCube only - DVD/SD Gecko fixed (thanks emukidid!)
* Translation updates (German and Dutch)
* Other minor changes

## 4.1.6 — March 30, 2010
* New core! Updated to Snes9x 1.52. Old save states will not work!
* DVD / USB 2.0 support via IOS 202. DVDx support has been dropped. It is
  highly recommended to install IOS 202 via the included installer
* Multi-language support (only French translation is fully complete)
* Thank you to everyone who submitted translations
* SMB improvements/bug fixes
* Minor video & input performance optimizations
* Now uses .srm files without "Auto" appended, if found
* Added option to disable crosshair

## 4.1.5 — December 23, 2009
* Changed default folders to snes9xgx/roms and snes9xgx/saves. Old folders
  will be automatically moved to the new location
* File browser now scrolls down to the last game when returning to browser
* Auto update for those using USB now works
* Fixed scrollbar up/down buttons
* Minor optimizations

## 4.1.4 — December 2, 2009
* Fixed SMB (for real this time!)
* Fixed snapshot loading regression

## 4.1.3 — November 30, 2009
* Fixed SMB
* Added separate horizontal/vertical zoom options
* Improved scrolling timing - the more you scroll, the fast it goes
* Fixed reset button on Wii console - now you can reset multiple times
* Minor code optimizations
* Reduce memory fragmentation - fixes out of memory crashes

## 4.1.2 — October 7, 2009
* Revamped filebrowser and file I/O
* Many, many other bug fixes

## 4.1.1 — September 19, 2009
* Fixed black screen bug

## 4.1.0 — September 16, 2009
* Text rendering corrections
* SMB improvements
* Built with latest libraries
* Video mode switching now works properly
* Other minor bugfixes and cleanup

## 4.0.9 — July 22, 2009
* Fixed "No game saves found." message when there are actually saves.
* Fixed shift key on keyboard
* Text scrolling works again
* Change default prompt window selection to "Cancel" button

## 4.0.8 — July 9, 2009
* Faster SMB/USB browsing
* Last browsed folder is now remembered
* Fixed controller mapping reset button
* Fixed no sound on GameCube version
* Directory names are no longer altered
* Preferences now only saved on exit
* Fixed on-screen keyboard glitches
* SRAM auto-saved on power-off from within a game
* Prevent 7z lockups, better 7z error messages
* Increase cheats limit from 30 to 150
* Cheats no longer effect next game loaded - they are cleared properly

## 4.0.7 — June 30, 2009
* Fixed auto-update
* Increased file browser listing to 10 entries, decreased font size
* Added text scrolling on file browser
* Added reset button for controller mappings
* Settings are now loaded from USB when loading the app from USB on HBC
* Fixed menu crashes caused by ogg player bugs
* Fixed memory card saving verification bug
* Fixed game savebrowser bugs
* Miscellaneous code cleanup/corrections

## 4.0.6 — May 30, 2009
* Fixed SD/USB corruption bug
* SMB works again
* GUI bugs fixed, GUI behavioral improvements

## 4.0.5 — May 26, 2009
* Improved stability
* Fixed broken SDHC from HBC 1.0.2 update
* Fixed issues with returning to menu from in-game
* Add option to disable rumble
* Auto-determines if HBC is present - returns to Wii menu otherwise
* Fixed Super Scope turbo button issue
* Miscellaneous bugfixes

## 4.0.4 — April 30, 2009
* Improved scrollbar
* Built with more stable libogc/libfat
* Fixed rumble bug in filebrowser
* Added confirmation prompts
* Fixed settings saving glitches

## 4.0.3 — April 23, 2009
* Settings resetting glitch fixed

## 4.0.2 — April 22, 2009
* GameCube controller home trigger fixed
* USB support fixed
* More stable SMB support
* Corrections/improvements to game saving/loading
* Video mode corrections
* hq2x filter no longer crashes hi-res games on unfiltered/filtered modes
* Corrections to cheat file parsing
* Super Scope turbo now activated when holding Down button
* Settings are now saved when exiting game menu settings area
* Super Scope pause button now works
* Invalid VRAM access is now allowed - should fix some homebrew games
* New video mode selection in menu (forcing a video mode is not recommended)

## 4.0.1 — April 13, 2009
* Fixed turning off autosave in menu
* Keyboard fixed, more keys added
* Fixed 7z loading from DVD
* Enable auto loading and renaming of SRAM save without "Auto" in the name
* PAL resolution fixed - no more letterboxing
* File browser scrollbar box now draggable, arrow buttons now scroll list
* Better handling of multiple on-screen wiimotes
* Menu restructured - new "Game Settings" menu

## 4.0.0 — April 4, 2009
* New GX-based menu, with a completely redesigned layout. Has Wiimote IR
  support, sounds, graphics, animation effects, and more
* Thanks to the3seashells for designing some top-notch artwork, to
  Peter de Man for composing the music, and a special thanks to shagkur for
  fixing libogc bugs that would have otherwise prevented the release
* Onscreen keyboard for changing save/load folders and network settings
* Menu configuration options (configurable exit button, wiimote orientation,
  volumes)
* Configurable button mapping for superscope, mouse and justifier
* New save manager, allowing multiple saves and save browsing. Shows
  screenshots for Snapshot saves, and save dates/times
* Experimental hq2x filter, contributed by michniewski

## 009 — January 27, 2009
* Faster SD/USB - new read-ahead cache
* Removed trigger of back to menu for Classic Controller right joystick
* Fixed a bug with reading files < 2048 bytes
* Fixed some memory leaks, buffer overflows, etc
* Code cleanup, other general bugfixes

## 008 — December 24, 2008
* Fixed unstable SD card access
* Proper SD/USB hotswap (Wii only)
* Auto-update feature (Wii only)
* Rewritten SMB access - speed boost, NTLM now supported (Wii only)
* Improved file access code
* Resetting preferences now resets controls
* Fixed "invalid file size" error on smaller games (eg: Space Invaders)
* Fixed hangup in Super Mario RPG
* Minor bug fixes

## 007 — November 19, 2008
* added: SDHC support
* added: SD/USB hot-swapping
* added: zoom saving
* added: IPS/UPS/PPF patch support
* added: Qoob modchip support (thanks emukidid!)
* added: Added console/remote power button support (Wii only)
* added: Added reset button support - resets game (Wii only)
* changed: Settings file is now named settings.xml and is stored in the same
           folder as the DOL - eg: apps/Snes9xGX/settings.xml (Wii only)
* fixed: swc, sfc file support
* fixed: inverted sound channels
* fixed: some game crashes
* fixed: snapshot saving for games with SPC7110, BS, DSP, or CX4
* fixed: justifier support
* fixed: superscope turbo button
* fixed: widescreen support
* fixed: ActRaiser 2 issues
* fixed: Invalid memory accesses in C4 and OBC1. MMX3 Toxic Seahorse stage
         now can be emulated with HDMA. (zones)
* fixed: Updated snapshot to prevent desync. Added some variables related to
         APU and HDMA. (gocha)
* fixed: zoom issues (thanks eke-eke!)
* fixed: original modes (thanks eke-eke!)
* fixed: vertical scaling for filtered/unfiltered modes (thanks eke-eke!)

## 006 — October 15, 2008
Tantric
* added: 480p for GameCube
* added: Sound sync
* added: 7z support
* changed: Faster SD/USB access (readahead cache enabled)
* fixed: Video offset issues
* fixed: BS-X games work now
* fixed: Wii DVD works now
* fixed: DVD re-enabled for GameCube
* fixed: Nunchuk analog stick issues
* fixed: Many crashes, memory leaks, etc

michniewski
* added: Video shift options
* changed: Turn DVD motor off option re-enabled for GameCube

## 005 — September 23, 2008
michniewski
* added: Superscope/mouse/justifier support, with Wii remote
* added: 3 render modes - Original, Filtered, Unfiltered
* added: widescreen compensation option
* added: DVD support on the Wii
* changed: zoom - limited range, added reset zoom option

Tantric
* added: now uses SNES 1.51 core (thanks to eke-eke for help with this)
* added: cheats menu! Loads .CHT file from /snes9x/cheats folder,
         .CHT file name must match file name of ROM
* added: load/save preference selector. ROM, SRAM, Freeze, and preferences
         are saved/loaded according to these
* added: preliminary Windows file share loading/saving (SMB) support on Wii:
		 You can input your network settings into snes9xGX.xml, or edit
		 s9xconfig.cpp from the source code and compile.
* added: 'Auto' settings for save/load - attempts to automatically determine
         your load/save device(s) - SD, USB, Memory Card, DVD, SMB
* added: ROM Information page
* added: Game Menu - all game-specific options are here now:
         SRAM save/load, Snapshot save/load, game reload, etc
* added: Credits page
* fixed: sd gecko works now
* fixed: full USB support
* changed: menu structure
* changed: preferences are now loaded and saved in XML format. You can open
		   snes9xGX.xml edit all settings, including some not available within
		   the program
* changed: if Home button is pressed when a game is running, Game Menu pops up
* changed: if preferences can't be loaded at the start and/or are reset,
           preferences menu pops up - remove to save your preferences!
* changed: SRAM load - game reloaded automatically after loading SRAM

## 004 — August 5, 2008
* added: option to disable AA filtering
         (snes graphics 'crisper', AA now default OFF)
* added: mapped zooming and turbo mode to classic controller
* added: preliminary usb support (loading)
* changed: sram and freezes now saved by filename, not internal romname.
           If you have multiple versions of the same game, you can now have
           srams and freezes for each version. A prompt to convert to the
           new naming is provided for sram only.
* changed: by default, autoload/save sram and freeze enabled

## 003 — July 25, 2008
* added: alphabetical file sorting
* added: background logo/backdrop + nicer menus
* added: scrolling in ROM selector
* fixed: switching between pal/ntsc ROMS doesn't mess up timings
* fixed: GC controller config works now
* fixed: freeze autoloading on ROM load
* fixed: zipped ROMS should now load in a reasonable time
* fixed: precompiled dols for autosaving to various locations (see readme)
* changed: GC default quickload slot (to sd) (thanks kerframil)
* changed: default load/save dirs are now "/snes9x/roms" and
           "/snes9x/saves/"  (thanks kerframil)
* changed: Classic X and Y defaults aren't switched
* changed: if autosave is enabled, it doesn't ask to save SRAM
           anymore. It is saved in the background.
* updated README

## 002 — July 21, 2008
* added: classic and nunchuk support
* added: all controllers can now be configured
* added: GC version (untested)
* changed: mappings are no longer stored in SRAM, but in config file.
           This means no per-game configurations, but one global
           config per controller.
* one makefile to make all versions. (thanks to snes9x143 SVN)


## 001 — July 12, 2008
* compiles with latest devkitppc (r15)
* now uses libfat (can use front sd slot on wii)
* updated menu items a bit
* wiimote support
* fixed: autoload sram/freeze
* fixed: rom plays immediately after loading

## older update history at the bottom

---

## Older History (pre-2.0.1, 2008–2009)

These entries predate semantic versioning and are kept for historical reference only.

## 2.0.1b8
* Added: SD slot B options for freezes, sram and loading of roms
* Changed: SMB options no longer displayed in menus when run on a Wii
* Changed: Game auto resumes running after resetting when choosing the "Reset
    Game" menu option
* Fixed (maybe): Reading of DVDs past the 1.36 GB barrier (Wii only) please
    test! - svpe

## 2.0.1b7
* Fixed: Zip compressed freezes to memory card could become corrupted as the
    file size changed - fixed this by deleting the existing file before writing
    a new one if the file size increased. If the file got smaller or stayed the
    same the original file is updated, using less of the existing file if the
    actual file size is smaller. A check is made before deleting the existing
    freeze file to ensure that there is enough space available for the new
    file. Note that additional space equivalent to the new file size must be
    available. If not enough space is available the original freeze is retained
    and the user is informed of the lack of space.
* Fixed: If option to auto-load freeze was selected, joypad config would not
    be restored since that is stored in SRAM. Resolved this for now by first
    loading SRAM if any and then loading the freeze. Obviously having to have
    both SRAM and freeze is not ideal, but this gets the job done if you have
    enough space on your memory card, SD card, etc.
* Added prompt when returning to the menu with autosave enabled allowing the
    user choose whether or not to perform the save. Press A to save or B if you
    don't wish to save.
* Added optional verification of Gamecube memory card saves. After writing
    the file it reads it back in and verifies that the written file matches
    what was to be saved. If it doesn't or if there was a problem opening the
    file it reports the problem to the user. Set this option in the preferences
    if desired.
* Added Reset Gamecube/Wii menu item
* Experimental DVD support for reading beyond 1.36 GB barrier on Wii. I have
    no way to test this, so please report on whether or not it works! Based on
    svpe's code.

NOTE: due to changes in the settings, this version will reset your emulator
options settings, so if you had saved preferences you will need to make your
changes to the emulator settings again and save them.

## 2.0.1b6a
* Fixed: Going up a directory when selecting a rom on a DVD wasn't working

## 2.0.1b6
* PAL Wii support - no separate version necessary! - eke-eke
* PAL roms now play at correct speed via internal timer, ntsc roms still use
    more accurate VSYNC timing - eke-eke
* Zipped freezes to memory card - take 9-12 blocks or so - based on denman's
    code
* Added option for auto save and load of freezes. For saving, can do both SRAM
    and Freeze if desired
* Memory card saving and loading shows a progress bar
* More miscellaneous ease-of-use improvements and cleanup
* Fixed: pressing B to get out of a rom file selection screen no longer drops
    you all the way back to the main menu. Now goes back to choice of where to
    load ROM (the "Load from DVD", "Load from SMB"... screen)
* Fixed: loading of joypad configuration in SRAM works again - no longer gets
    messed up

## 2.0.1b5
* B button implemented in all menus (returns to previous menu)
* Fixed bug when freezing state to SD card - would crash if SD support was not
    previously initialized
* Fixed double A button press needed after manual prefs/sram save to memory card
* Fixed delay after pressing A button after saving freeze to SD card
* Fixed problem of ".srm" SRAM file being created when SRAM was saved with no
    ROM loaded
* Fixed version number in SRAM and preferences
* Minor other code revisions

## 2.0.1b1 through 2.0.1b4
* SRAM saving and loading from snes9x on other platforms via SD card or SMB
* Games now autostart once loaded
* After manually loading SRAM the emulator is automatically reset
* Optional auto-loading of SRAM from memory card, SD or SMB after game loads
* Optional auto-saving of SRAM to memory card, SD or SMB when returning to menu
* TurboMode
* Global emulator preferences
* Menus redesigned (hopefully for the better!)
* Comes in 6 variants, each auto-loading/saving preferences/sram to a different
  location: mcslota, mcslotb, sdslota, sdslotb, smb, and noload
* ROM injector works again
* A number of small improvements and bug fixes

## 2.0 WIP6
* Port of SNES9X 1.50
* SMB support
* SD support
* Greatly improved emulation and timing for NTSC roms
* Save states (freezes) to SD and SMB
* Screen zoom
* Improved font and display
* ROM injector
* ... and more ...
