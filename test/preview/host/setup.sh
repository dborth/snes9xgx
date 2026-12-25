#!/bin/sh
# Installs what the menu preview needs on Debian / Ubuntu (run as root, or with sudo)
set -e
apt-get update -qq
apt-get install -y -qq g++ make python3 pkg-config gettext libfreetype-dev libpng-dev zlib1g-dev \
	libvorbisidec-dev libogg-dev libmxml-dev
