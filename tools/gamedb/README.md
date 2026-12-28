# Game database

Tells Snes9x GX how many people a game is for and which accessory it takes, by ROM CRC32.
The generated `source/gamedb_data.h` is committed: builds need neither Python nor a network.

To change an accessory, edit `devices_snes.txt`, then regenerate:

    git clone https://github.com/libretro/libretro-database.git
    git -C libretro-database checkout 59bfa1229898683cb3014219ec8130b62157c429
    tools/gamedb/generate.py libretro-database
    make -C test/unit

Player counts come from [libretro-database](https://github.com/libretro/libretro-database),
licensed CC BY-SA 4.0.
