# sigmatch

Names known library functions in `main.dol` using Dolphin's signature database.

```sh
clang -O2 -o build/sigmatch tools/sigmatch/sigmatch.c
build/sigmatch orig/main.dol third_party/ModernGekko-Template/lib/ModernGekko/vendor/dolphin/Data/Sys/totaldb.dsy > build/symbols/raw.map
python3 tools/sigmatch/filter.py build/symbols/raw.map > build/symbols/symbols.map
python3 tools/sigmatch/callers.py orig/main.dol 0x803FC604 build/symbols/symbols.map
```

- `sigmatch.c` checks every `bl` target against the database with Dolphin's
  opcode-only checksum. Matches must end in a return or tail branch.
- `filter.py` drops collisions: short functions only count when they come from
  a library the game links (Wii SDK, Metrowerks runtime), names that match at
  more than one address are discarded, and so are JSystem names.
- `callers.py` lists call sites of an address, with the nearest named symbol.

On Boom Blox this names about 980 functions (Wii SDK: OS, GX, DVD, NAND,
WPAD, Bluetooth; MSL). The output stays in `build/` because it is derived from
the game binary.
