#!/bin/bash
# Build and install mxml for Nintendo Switch homebrew.
#
# devkitPro packages mxml only for PowerPC (ppc-mxml), not for Switch, so
# snes9xgx's Switch build has to provide it. This mirrors the ppc-mxml PKGBUILD
# (same version and checksum) but builds only the static library; the mxml
# test and doc tools are not needed and are not cross-linked.
#
# Used by CI, and runnable locally from a devkitPro MSYS2 / Linux shell:
#   bash .github/scripts/build-mxml-switch.sh
set -euo pipefail

VERSION=3.3.1
SHA256=0c663ed1fe393b5619f80101798202eea43534abd7c8aff389022fd8c1dacc32
URL="https://github.com/michaelrsweet/mxml/releases/download/v${VERSION}/mxml-${VERSION}.tar.gz"

DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITPRO
if [ -f "$DEVKITPRO/switchvars.sh" ]; then
	# from the dkp-toolchain-vars package (present in the devkitpro/devkita64 image)
	source "$DEVKITPRO/switchvars.sh"
else
	# Not installed (e.g. a local MSYS2 install that only has switch-dev): same
	# environment as devkitPro's switchvars.sh
	export DEVKITA64="$DEVKITPRO/devkitA64"
	export PATH="$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH"
	export TOOL_PREFIX=aarch64-none-elf-
	export CC=${TOOL_PREFIX}gcc CXX=${TOOL_PREFIX}g++
	export AR=${TOOL_PREFIX}gcc-ar RANLIB=${TOOL_PREFIX}gcc-ranlib
	export PORTLIBS_PREFIX="$DEVKITPRO/portlibs/switch"
	export PATH="$PORTLIBS_PREFIX/bin:$PATH"
	export ARCH="-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIC -ftls-model=local-exec"
	export CFLAGS="${ARCH} -O2 -ffunction-sections -fdata-sections"
	export CXXFLAGS="${CFLAGS}"
	export CPPFLAGS="-D__SWITCH__ -I${PORTLIBS_PREFIX}/include -isystem ${DEVKITPRO}/libnx/include"
	export LDFLAGS="${ARCH} -L${PORTLIBS_PREFIX}/lib -L${DEVKITPRO}/libnx/lib"
	export LIBS="-lnx"
fi
command -v aarch64-none-elf-gcc >/dev/null || { echo "aarch64-none-elf-gcc not found; is devkitA64 installed in $DEVKITPRO?" >&2; exit 1; }

if [ -f "$PORTLIBS_PREFIX/lib/libmxml.a" ] && [ -f "$PORTLIBS_PREFIX/include/mxml.h" ]; then
	echo "mxml already installed in $PORTLIBS_PREFIX"
	exit 0
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"

curl -fL --retry 5 --retry-delay 5 -o mxml.tar.gz "$URL"
echo "$SHA256  mxml.tar.gz" | sha256sum -c -
tar xzf mxml.tar.gz
cd "mxml-${VERSION}"

./configure --prefix="$PORTLIBS_PREFIX" --host=aarch64-none-elf \
	--disable-shared --enable-static --disable-threads
make libmxml.a

install -d "$PORTLIBS_PREFIX/lib/pkgconfig" "$PORTLIBS_PREFIX/include"
install -m 644 libmxml.a "$PORTLIBS_PREFIX/lib/libmxml.a"
install -m 644 mxml.h "$PORTLIBS_PREFIX/include/mxml.h"
install -m 644 mxml.pc "$PORTLIBS_PREFIX/lib/pkgconfig/mxml.pc"
install -Dm 644 LICENSE "$PORTLIBS_PREFIX/licenses/switch-mxml/LICENSE"
echo "Installed mxml ${VERSION} to $PORTLIBS_PREFIX"
