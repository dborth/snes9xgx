#!/bin/sh
# Builds your game into a .wuhb:   sh build.sh
# Edit these first. They are what the Wii U Menu shows.
NAME="My SNES Game"
SHORT_NAME="My SNES Game"
AUTHOR="Your Name"
OUTPUT="MySNESGame.wuhb"

cd "$(dirname "$0")" || exit 1

# The tool: in tools/, then on the PATH, then in a devkitPro install
if [ -f tools/wuhbtool ]; then
	chmod +x tools/wuhbtool 2>/dev/null
	TOOL=tools/wuhbtool
elif command -v wuhbtool >/dev/null 2>&1; then
	TOOL=wuhbtool
elif [ -x "${DEVKITPRO:-/opt/devkitpro}/tools/bin/wuhbtool" ]; then
	TOOL="${DEVKITPRO:-/opt/devkitpro}/tools/bin/wuhbtool"
else
	echo "wuhbtool not found. Put it in the tools folder (see tools/README.txt)." >&2
	exit 1
fi

if [ ! -f snes9xgx-wiiu.rpx ]; then
	echo "snes9xgx-wiiu.rpx not found: it belongs in this folder, next to build.sh." >&2
	exit 1
fi

# Something besides autoboot.ini and settings.xml must be in content/: the game
if [ -z "$(find content -type f ! -name autoboot.ini ! -name settings.xml ! -name '*.txt' 2>/dev/null | head -n 1)" ]; then
	echo "content/ has no game in it: put your ROM there (see README.md)." >&2
	exit 1
fi

"$TOOL" snes9xgx-wiiu.rpx "$OUTPUT" \
	--content=content \
	--name="$NAME" \
	--short-name="$SHORT_NAME" \
	--author="$AUTHOR" \
	--icon=meta/icon.png \
	--tv-image=meta/tv_splash.png \
	--drc-image=meta/drc_splash.png || exit 1

echo
echo "Built $OUTPUT. Copy it to wiiu/apps/ on your SD card."
