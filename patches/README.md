# patches

Fixes to upstream code that `tools/setup.sh` applies after fetching it.

- `dolrecomp-llvm-macho-sections.patch`: DolRecomp's LLVM backend gives cold
  float fix-up helpers an ELF section name (`.text.unlikely.*`), which LLVM
  rejects when targeting Mach-O (macOS). Only set it on ELF targets.
  Applied to `lib/DolRecomp` and to ModernGekko's vendored copy.
- `moderngekko-native-region-query.patch`: DolRecomp's LLVM output calls
  `ppc_native_region_available`, which ModernGekko's runtime CPU helpers
  (`GXRuntime/src/core/cpu.c`) do not define, so LLVM modules fail to link.
  Adds it, mirroring DolRecomp's implementation. The two `CPUState` layouts
  were checked to match field for field.
