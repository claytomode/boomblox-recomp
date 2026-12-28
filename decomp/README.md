# Boom Blox decomp

Decompiled C++ for the parts of Boom Blox (RBKE69 rev 0) that mods need, checked
function by function against `main.dol` with the game's own compiler. Background and
evidence: [docs/decomp-feasibility.md](../docs/decomp-feasibility.md).

## Layout

- `include/common.h`: shared types and runtime declarations. `include/SYSTEM.h`: one
  header per system with its class layouts, each field commented with its offset.
- `src/SYSTEM/*.cpp`: decompiled functions. Put the address in a comment above each one.
- `names/SYSTEM.txt`: `ADDR MANGLED_NAME  # note` lines for the functions, vtables
  (`__vt__N...`) and globals the system defines or calls. Every names file is loaded, so
  names from one system resolve calls in another. A name says what we think a thing is.
  Names are ours unless a string in the binary gives them.

## Checking

```sh
python3 tools/decomp/spike.py fetch      # once: dtk, objdiff, wibo, compilers, patched DOL
python3 tools/decomp/spike.py setup      # once: base dtk analysis
python3 tools/decomp/match.py SYSTEM     # compile and diff every named function
python3 tools/decomp/match.py SYSTEM --show 8015A524
python3 tools/decomp/match.py --check-names
```

Verdicts:

- **M:** exact, with literals compared by value.
- **ctx:** exact apart from what the rest of the bulk TU decides: the `.data` symbol that
  strings or jump tables are addressed from, and `addi` offsets into it that all shift
  by the same amount.
- **A percentage:** not matched.

Flags are `Wii/1.0RC1 -O4,p -inline off -fp_contract on` for game code. Code outside
the game block (EA framework, about 0x80250000 and up) may differ. A source file can
override them with a first line `// match-flags: ...` and `// match-compiler: GC/3.0a5.2`.

## Rules

- **Tags.** A function is [V] only when it reaches M or ctx. Field names, class names and
  roles stay [I] unless the binary or a running game shows them.
- **Content.** Only hand-written code goes in this folder: no disassembly dumps, no
  copied data.
- **Writing for the compiler.** Inlining is off, so write small helpers as real
  functions. CodeWarrior places the vptr after the data of the class that declares the
  first virtual, so the game's root classes declare their virtuals before any data.
