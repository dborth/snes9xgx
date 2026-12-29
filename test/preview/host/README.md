# Menu preview

Runs the application's real menus on a PC and saves screenshots. No devkitPro, SDL, GPU or display.

```
sh host/setup.sh            # once (Debian / Ubuntu)
make                        # every script in scripts/, 4:3   -> out/<script>/*.png
make WIDE=1                 # 16:9                            -> out-wide/<script>/*.png
make shots SCRIPT=game      # one script
make SD=1                   # the SD art (GameCube, Wii)  -> out-sd/, out-sd-wide/
make SAN=1                  # with address and undefined-behaviour sanitizers
```

Run these from `test/preview`.

## What is real and what is not

Real: the menus, widgets, libgui (layout, text, triggers, input repeat), preferences, file browser,
the SDL build's thread and filesystem drivers, the assets (HD `images_hd`, or SD `images` with `SD=1`) and
translations.

Replaced: video (a software renderer, `HostPlatform.cpp`), input (the script), audio (silent), and in
the emulators the core and the emulator video and audio drivers (`emulator.cpp`). A "game" is a blank
backdrop, so ROM files are only names.

So it shows layout, alignment, clipping, focus and navigation, and catches logic and memory errors in
that code. It does not show: GX / GX2 / deko3d / SDL_GPU rendering differences (filtering, rounding),
options compiled only for a console (`#ifdef HW_RVL`, `__WIIU__`, `__SWITCH__`: the preview takes the
`__linux__` branches, also with `SD=1`), sound, rumble or timing on hardware.

## Scripts

One command per line, `#` starts a comment. Each script starts from a fresh copy of `fixtures/home`
as `$HOME`. The script's end quits.

| Command | Does |
|---|---|
| `wait <frames>` | runs frames (60 a second) |
| `press <button> [times]` | taps: `a b x y 1 2 up down left right plus minus home l r zl zr` |
| `hold <button> <frames>` | holds it, for repeat and scrolling |
| `stick <x> <y> <frames>` | holds the left analog stick (-1 to 1, y up), then lets go |
| `battery <percent>` | the battery level every connected controller reports (0, the start, reports none) |
| `point <x> <y>` / `nopoint` | shows or removes the pointer |
| `click <x> <y>` | points and presses A |
| `snap <name>` | saves the frame as `<name>.png` |

Coordinates are canvas units (480 high; 640 wide at 4:3, 856 at 16:9). For x, `r100` is 100 from the
right edge and `c-20` is 20 left of the middle, so one script serves both shapes. A PNG pixel is
canvas x 1.5 (`SCALE=`).

## Checking a change

```
make && cp -r out /tmp/before      # before editing
# ...edit...
make && python3 host/compare.py /tmp/before out     # lists changed screens, sheets go in diff/
```

`compare.py` needs Pillow. Look at the pictures: a click that misses still produces a screenshot.

## Keeping it working

- A new menu call into the emulator core fails to link: add a stand-in to `emulator.cpp`.
- A new pure virtual in a driver interface fails to compile: add it to `HostPlatform.cpp`.
- A moved button leaves a script on the wrong screen: update its coordinates.
- `host/` is the same in libgui and every application. Change it in all of them.
