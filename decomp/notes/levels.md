# Levels: decomp notes

Level loading: the generic reader layer (`PQRS::Core::IO`: `Value`, `Key`, `Node` /
`Group` / `Property`, the typed property listeners and `GroupLoader`), the `.lvl` top
level (`LevelFile`), and `LevelData` with its section handlers. Code:
`decomp/src/levels/{value,listeners,hashmap,leveldata}.cpp`, layouts:
`decomp/include/levels.h`, names: `decomp/names/levels.txt`. Check with
`python3 tools/decomp/match.py levels`.

Tags follow `decomp/README.md`: a function is [V] when it is M or ctx; a field offset and
width are [V] when a matched (or ctx / base-only) function reads or writes it; names and
meanings are [I] unless a string in the binary gives them (allocation tags and key names
are strings, so those names are [V]).

## Result

274 functions compiled and diffed, all with the default flags
(`Wii/1.0RC1 -O4,p -inline off -fp_contract on`): **250 M, 18 ctx, 6 unmatched**.

- ctx (18): the ten `GroupLoader::Add*` functions and `AddGroup`, the `LevelData` section
  handlers, `LevelFile`'s constructor, `VectorBase`'s constructor and `LevelGrid`'s
  constructor. All address allocation tags or allocator names in `.data`.
- Unmatched, but **only data addressing differs** (every instruction and register is the
  same except the bulk-TU base symbol and a uniform offset on each key):
  `LevelData::LoadRuleChild` 99.5%, `LevelData::LoadGlobal` 99.4%, `LevelFile::Load`
  99.3%. `LevelData::Load` 99.2% has that plus the two base registers (keys in `.bss`,
  strings in `.data`) swapped between r29 and r30. The game's keys are file-static `Key`
  objects in one bulk TU's `.bss` (0x805F0840 + offset, one `Key` every 0x20 bytes), and
  match.py's ctx rule recognises one shifted base but not keys at a different base than
  ours. I did not pad the key table to force the offsets (padding hacks are out).
- Unmatched, code identical: `Key::Key()` 99.8% (its `""` sits in `.sdata` at
  0x805E1350 in the original, which the literal rule does not accept);
  `CStrHash::operator()` 91.7% (one loop-alignment `nop` whose presence depends on the
  function's offset inside the object).
- Compiled but not compared: `LevelGrid::Cell` (0x80113DC4). dtk merges it with a 4-byte
  branch stub at 0x80113DC0 into one 0x40 symbol, so there is no address to pair it with.
  Its code is in the source and the formula is below.

Time (rough, not measured per function): a few minutes per function on average, most of it on the 0x30-0x80 byte
template and accessor functions; the big handlers took 20-40 minutes each, mostly naming
callees.

## Functions

| Address | Size | Verdict | Mangled | Demangled | Notes |
|---|---|---|---|---|---|
| 8001C3BC | 0x68 | M | `__dt__3KeyFv` | `Key::~Key()` |  |
| 8001C424 | 0x5c | M | `__dt__Q44PQRS4Core2IO9StringPtrFv` | `PQRS::Core::IO::StringPtr::~StringPtr()` |  |
| 8001C4CC | 0x3c | M | `__ct__3KeyFRC3Key` | `Key::Key(const Key&)` |  |
| 8001C508 | 0x8 | M | `__ct__Q44PQRS4Core2IO9StringPtrFPQ25eastl6string` | `PQRS::Core::IO::StringPtr::StringPtr(eastl::string*)` |  |
| 8001C868 | 0x5c | 99.8% | `__ct__3KeyFv` | `Key::Key()` | "" literal sits in .sdata (0x805E1350) in the original; code identical |
| 8001C8C4 | 0x44 | M | `ToValue__Q34PQRS4Core2IOFPCc` | `PQRS::Core::IO::ToValue(const char*)` |  |
| 8001C908 | 0x4c | M | `__as__Q44PQRS4Core2IO5ValueFPCc` | `PQRS::Core::IO::Value::operator=(const char*)` |  |
| 8001C954 | 0x34 | M | `Reset__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::Reset()` |  |
| 8001EE50 | 0x54 | M | `__dt__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>Fv` | `Ref<PQRS::Data::LevelData::ColorWheelData>::~Ref()` |  |
| 8001EEA4 | 0x14 | M | `Release__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>Fv` | `Ref<PQRS::Data::LevelData::ColorWheelData>::Release()` |  |
| 8001EEB8 | 0x14 | M | `Swap__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>FR43Ref<Q44PQRS4Data9LevelData14ColorWheelData>` | `Ref<PQRS::Data::LevelData::ColorWheelData>::Swap(Ref<PQRS::Data::LevelData::ColorWheelData>&)` |  |
| 8001EF04 | 0x14 | M | `AddRef__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>Fv` | `Ref<PQRS::Data::LevelData::ColorWheelData>::AddRef()` |  |
| 80033920 | 0x54 | M | `__eq__3KeyCFRC3Key` | `Key::operator==(const Key&) const` |  |
| 80034390 | 0x58 | M | `__dt__Q44PQRS4Core2IO12GroupHashMapFv` | `PQRS::Core::IO::GroupHashMap::~GroupHashMap()` |  |
| 800343E8 | 0x64 | M | `__dt__Q44PQRS4Core2IO8GroupMapFv` | `PQRS::Core::IO::GroupMap::~GroupMap()` |  |
| 8003444C | 0x1c | M | `DoFreeBuckets__Q44PQRS4Core2IO8GroupMapFPPQ44PQRS4Core2IO9GroupNodeUi` | `PQRS::Core::IO::GroupMap::DoFreeBuckets(PQRS::Core::IO::GroupNode**, unsigned int)` |  |
| 80034468 | 0x3c | M | `clear__Q44PQRS4Core2IO8GroupMapFv` | `PQRS::Core::IO::GroupMap::clear()` |  |
| 800344A4 | 0x58 | M | `__dt__Q44PQRS4Core2IO11PropHashMapFv` | `PQRS::Core::IO::PropHashMap::~PropHashMap()` |  |
| 800344FC | 0x64 | M | `__dt__Q44PQRS4Core2IO7PropMapFv` | `PQRS::Core::IO::PropMap::~PropMap()` |  |
| 80034560 | 0x1c | M | `DoFreeBuckets__Q44PQRS4Core2IO7PropMapFPPQ44PQRS4Core2IO8PropNodeUi` | `PQRS::Core::IO::PropMap::DoFreeBuckets(PQRS::Core::IO::PropNode**, unsigned int)` |  |
| 8003457C | 0x3c | M | `clear__Q44PQRS4Core2IO7PropMapFv` | `PQRS::Core::IO::PropMap::clear()` |  |
| 80034670 | 0xb0 | M | `__dt__Q44PQRS4Core2IO11GroupLoaderFv` | `PQRS::Core::IO::GroupLoader::~GroupLoader()` |  |
| 80034720 | 0x94 | M | `DeleteListeners__Q34PQRS4Core2IOFQ44PQRS4Core2IO9GroupIterQ44PQRS4Core2IO9GroupIter` | `PQRS::Core::IO::DeleteListeners(PQRS::Core::IO::GroupIter, PQRS::Core::IO::GroupIter)` |  |
| 800347B4 | 0x1c | M | `__ne__Q34PQRS4Core2IOFRCQ44PQRS4Core2IO13GroupIterBaseRCQ44PQRS4Core2IO13GroupIterBase` | `PQRS::Core::IO::operator!=(const PQRS::Core::IO::GroupIterBase&, const PQRS::Core::IO::GroupIterBase&)` |  |
| 800347D0 | 0x30 | M | `__pp__Q44PQRS4Core2IO9GroupIterFv` | `PQRS::Core::IO::GroupIter::operator++()` |  |
| 80034800 | 0x34 | M | `increment__Q44PQRS4Core2IO13GroupIterBaseFv` | `PQRS::Core::IO::GroupIterBase::increment()` |  |
| 80034834 | 0x40 | M | `__dt__Q44PQRS4Core2IO13GroupListenerFv` | `PQRS::Core::IO::GroupListener::~GroupListener()` |  |
| 80034874 | 0x8 | M | `__ml__Q44PQRS4Core2IO9GroupIterCFv` | `PQRS::Core::IO::GroupIter::operator*() const` |  |
| 8003487C | 0x14 | M | `end__Q44PQRS4Core2IO8GroupMapFv` | `PQRS::Core::IO::GroupMap::end()` |  |
| 80034890 | 0x38 | M | `__ct__Q44PQRS4Core2IO9GroupIterFPPQ44PQRS4Core2IO9GroupNode` | `PQRS::Core::IO::GroupIter::GroupIter(PQRS::Core::IO::GroupNode**)` |  |
| 800348C8 | 0xc | M | `__ct__Q44PQRS4Core2IO13GroupIterBaseFPQ44PQRS4Core2IO9GroupNodePPQ44PQRS4Core2IO9GroupNode` | `PQRS::Core::IO::GroupIterBase::GroupIterBase(PQRS::Core::IO::GroupNode*, PQRS::Core::IO::GroupNode**)` |  |
| 800348D4 | 0x44 | M | `begin__Q44PQRS4Core2IO8GroupMapFv` | `PQRS::Core::IO::GroupMap::begin()` |  |
| 80034918 | 0x34 | M | `increment_bucket__Q44PQRS4Core2IO13GroupIterBaseFv` | `PQRS::Core::IO::GroupIterBase::increment_bucket()` |  |
| 8003494C | 0x94 | M | `DeleteListeners__Q34PQRS4Core2IOFQ44PQRS4Core2IO8PropIterQ44PQRS4Core2IO8PropIter` | `PQRS::Core::IO::DeleteListeners(PQRS::Core::IO::PropIter, PQRS::Core::IO::PropIter)` |  |
| 800349E0 | 0x1c | M | `__ne__Q34PQRS4Core2IOFRCQ44PQRS4Core2IO12PropIterBaseRCQ44PQRS4Core2IO12PropIterBase` | `PQRS::Core::IO::operator!=(const PQRS::Core::IO::PropIterBase&, const PQRS::Core::IO::PropIterBase&)` |  |
| 800349FC | 0x30 | M | `__pp__Q44PQRS4Core2IO8PropIterFv` | `PQRS::Core::IO::PropIter::operator++()` |  |
| 80034A2C | 0x34 | M | `increment__Q44PQRS4Core2IO12PropIterBaseFv` | `PQRS::Core::IO::PropIterBase::increment()` |  |
| 80034A60 | 0x40 | M | `__dt__Q44PQRS4Core2IO16PropertyListenerFv` | `PQRS::Core::IO::PropertyListener::~PropertyListener()` |  |
| 80034AA0 | 0x8 | M | `__ml__Q44PQRS4Core2IO8PropIterCFv` | `PQRS::Core::IO::PropIter::operator*() const` |  |
| 80034AA8 | 0x14 | M | `end__Q44PQRS4Core2IO7PropMapFv` | `PQRS::Core::IO::PropMap::end()` |  |
| 80034ABC | 0x38 | M | `__ct__Q44PQRS4Core2IO8PropIterFPPQ44PQRS4Core2IO8PropNode` | `PQRS::Core::IO::PropIter::PropIter(PQRS::Core::IO::PropNode**)` |  |
| 80034AF4 | 0xc | M | `__ct__Q44PQRS4Core2IO12PropIterBaseFPQ44PQRS4Core2IO8PropNodePPQ44PQRS4Core2IO8PropNode` | `PQRS::Core::IO::PropIterBase::PropIterBase(PQRS::Core::IO::PropNode*, PQRS::Core::IO::PropNode**)` |  |
| 80034B00 | 0x44 | M | `begin__Q44PQRS4Core2IO7PropMapFv` | `PQRS::Core::IO::PropMap::begin()` |  |
| 80034B44 | 0x34 | M | `increment_bucket__Q44PQRS4Core2IO12PropIterBaseFv` | `PQRS::Core::IO::PropIterBase::increment_bucket()` |  |
| 80034B78 | 0x54 | M | `AddPropertyListener__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPQ44PQRS4Core2IO16PropertyListener` | `PQRS::Core::IO::GroupLoader::AddPropertyListener(const Key&, PQRS::Core::IO::PropertyListener*)` |  |
| 80034BCC | 0x58 | M | `__dt__Q44PQRS4Core2IO9PropEntryFv` | `PQRS::Core::IO::PropEntry::~PropEntry()` |  |
| 80034C24 | 0x44 | M | `__ct__Q44PQRS4Core2IO9PropEntryFRC3KeyRCPQ44PQRS4Core2IO16PropertyListener` | `PQRS::Core::IO::PropEntry::PropEntry(const Key&, PQRS::Core::IO::PropertyListener* const&)` |  |
| 80034C68 | 0x54 | M | `AddGroupListener__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPQ44PQRS4Core2IO13GroupListener` | `PQRS::Core::IO::GroupLoader::AddGroupListener(const Key&, PQRS::Core::IO::GroupListener*)` |  |
| 80034CBC | 0x58 | M | `__dt__Q44PQRS4Core2IO10GroupEntryFv` | `PQRS::Core::IO::GroupEntry::~GroupEntry()` |  |
| 80034D14 | 0x44 | M | `__ct__Q44PQRS4Core2IO10GroupEntryFRC3KeyRCPQ44PQRS4Core2IO13GroupListener` | `PQRS::Core::IO::GroupEntry::GroupEntry(const Key&, PQRS::Core::IO::GroupListener* const&)` |  |
| 80034D58 | 0x74 | ctx | `AddGroup__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPQ44PQRS4Core2IO11GroupLoader` | `PQRS::Core::IO::GroupLoader::AddGroup(const Key&, PQRS::Core::IO::GroupLoader*)` | string/tag or bulk-TU data offsets only |
| 80034DCC | 0xc | M | `__nw__Q44PQRS4Core2IO24GroupLoaderGroupListenerFUlPCc` | `PQRS::Core::IO::GroupLoaderGroupListener::operator new(unsigned long, const char*)` |  |
| 80034DD8 | 0xc | M | `Alloc__Q44PQRS4Core2IO12ListenerPoolFv` | `PQRS::Core::IO::ListenerPool::Alloc()` |  |
| 80034DE4 | 0x74 | ctx | `AddBool__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPb` | `PQRS::Core::IO::GroupLoader::AddBool(const Key&, bool*)` | string/tag or bulk-TU data offsets only |
| 80034E58 | 0xc | M | `__nw__Q44PQRS4Core2IO20BoolPropertyListenerFUlPCc` | `PQRS::Core::IO::BoolPropertyListener::operator new(unsigned long, const char*)` |  |
| 80034E64 | 0x74 | ctx | `AddColor__Q44PQRS4Core2IO11GroupLoaderFRC3KeyP5Color` | `PQRS::Core::IO::GroupLoader::AddColor(const Key&, Color*)` | string/tag or bulk-TU data offsets only |
| 80034ED8 | 0xc | M | `__nw__Q44PQRS4Core2IO21ColorPropertyListenerFUlPCc` | `PQRS::Core::IO::ColorPropertyListener::operator new(unsigned long, const char*)` |  |
| 80034EE4 | 0x74 | ctx | `AddFloat__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPf` | `PQRS::Core::IO::GroupLoader::AddFloat(const Key&, float*)` | string/tag or bulk-TU data offsets only |
| 80034F58 | 0xc | M | `__nw__Q44PQRS4Core2IO21FloatPropertyListenerFUlPCc` | `PQRS::Core::IO::FloatPropertyListener::operator new(unsigned long, const char*)` |  |
| 80034F64 | 0x74 | ctx | `AddScalarInt__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPi` | `PQRS::Core::IO::GroupLoader::AddScalarInt(const Key&, int*)` | string/tag or bulk-TU data offsets only |
| 80034FD8 | 0xc | M | `__nw__Q44PQRS4Core2IO25ScalarIntPropertyListenerFUlPCc` | `PQRS::Core::IO::ScalarIntPropertyListener::operator new(unsigned long, const char*)` |  |
| 80034FE4 | 0x74 | ctx | `AddWString__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPQ25eastl7wstring` | `PQRS::Core::IO::GroupLoader::AddWString(const Key&, eastl::wstring*)` | string/tag or bulk-TU data offsets only |
| 80035058 | 0xc | M | `__nw__Q44PQRS4Core2IO23WStringPropertyListenerFUlPCc` | `PQRS::Core::IO::WStringPropertyListener::operator new(unsigned long, const char*)` |  |
| 80035064 | 0x74 | ctx | `AddString__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPQ25eastl6string` | `PQRS::Core::IO::GroupLoader::AddString(const Key&, eastl::string*)` | string/tag or bulk-TU data offsets only |
| 800350D8 | 0xc | M | `__nw__Q44PQRS4Core2IO22StringPropertyListenerFUlPCc` | `PQRS::Core::IO::StringPropertyListener::operator new(unsigned long, const char*)` |  |
| 800350E4 | 0x74 | ctx | `AddVec3__Q44PQRS4Core2IO11GroupLoaderFRC3KeyP7Vector4` | `PQRS::Core::IO::GroupLoader::AddVec3(const Key&, Vector4*)` | string/tag or bulk-TU data offsets only |
| 80035158 | 0xc | M | `__nw__Q44PQRS4Core2IO20Vec3PropertyListenerFUlPCc` | `PQRS::Core::IO::Vec3PropertyListener::operator new(unsigned long, const char*)` |  |
| 80035164 | 0x74 | ctx | `AddRotation__Q44PQRS4Core2IO11GroupLoaderFRC3KeyP4Quat` | `PQRS::Core::IO::GroupLoader::AddRotation(const Key&, Quat*)` | string/tag or bulk-TU data offsets only |
| 800351D8 | 0xc | M | `__nw__Q44PQRS4Core2IO24RotationPropertyListenerFUlPCc` | `PQRS::Core::IO::RotationPropertyListener::operator new(unsigned long, const char*)` |  |
| 800351E4 | 0x74 | ctx | `AddStringHash__Q44PQRS4Core2IO11GroupLoaderFRC3KeyPUi` | `PQRS::Core::IO::GroupLoader::AddStringHash(const Key&, unsigned int*)` | string/tag or bulk-TU data offsets only |
| 80035258 | 0xc | M | `__nw__Q44PQRS4Core2IO26StringHashPropertyListenerFUlPCc` | `PQRS::Core::IO::StringHashPropertyListener::operator new(unsigned long, const char*)` |  |
| 80035264 | 0xf0 | M | `HandleProperty__Q44PQRS4Core2IO11GroupLoaderFPQ44PQRS4Core2IO4NodeRb` | `PQRS::Core::IO::GroupLoader::HandleProperty(PQRS::Core::IO::Node*, bool&)` |  |
| 80035354 | 0x8 | M | `__ml__Q44PQRS4Core2IO13PropConstIterCFv` | `PQRS::Core::IO::PropConstIter::operator*() const` |  |
| 8003535C | 0x3c | M | `__ct__Q44PQRS4Core2IO13PropConstIterFRCQ44PQRS4Core2IO8PropIter` | `PQRS::Core::IO::PropConstIter::PropConstIter(const PQRS::Core::IO::PropIter&)` |  |
| 80035398 | 0xbc | M | `find__Q44PQRS4Core2IO7PropMapFRC3Key` | `PQRS::Core::IO::PropMap::find(const Key&)` |  |
| 80035454 | 0x3c | M | `__ct__Q44PQRS4Core2IO8PropIterFRCQ44PQRS4Core2IO8PropIter` | `PQRS::Core::IO::PropIter::PropIter(const PQRS::Core::IO::PropIter&)` |  |
| 80035490 | 0x30 | M | `__ct__Q44PQRS4Core2IO8PropIterFPQ44PQRS4Core2IO8PropNodePPQ44PQRS4Core2IO8PropNode` | `PQRS::Core::IO::PropIter::PropIter(PQRS::Core::IO::PropNode*, PQRS::Core::IO::PropNode**)` |  |
| 800354C0 | 0x84 | M | `DoFindNode__Q44PQRS4Core2IO7PropMapCFPQ44PQRS4Core2IO8PropNodeRC3KeyUi` | `PQRS::Core::IO::PropMap::DoFindNode(PQRS::Core::IO::PropNode*, const Key&, unsigned int) const` |  |
| 80035544 | 0x4c | M | `compare__Q44PQRS4Core2IO7PropMapCFRC3KeyUiPQ44PQRS4Core2IO8PropNode` | `PQRS::Core::IO::PropMap::compare(const Key&, unsigned int, PQRS::Core::IO::PropNode*) const` |  |
| 80035590 | 0xc | M | `__cl__Q44PQRS4Core2IO8KeyEqualCFRC3KeyRC3Key` | `PQRS::Core::IO::KeyEqual::operator()(const Key&, const Key&) const` |  |
| 8003559C | 0x8 | M | `__cl__Q44PQRS4Core2IO12PropUseFirstCFRCQ44PQRS4Core2IO9PropEntry` | `PQRS::Core::IO::PropUseFirst::operator()(const PQRS::Core::IO::PropEntry&) const` |  |
| 800355A4 | 0x10 | M | `bucket_index__Q44PQRS4Core2IO7PropMapCFRC3KeyUiUi` | `PQRS::Core::IO::PropMap::bucket_index(const Key&, unsigned int, unsigned int) const` |  |
| 800355B4 | 0x10 | M | `__cl__Q44PQRS4Core2IO12ModRangeHashCFUiUi` | `PQRS::Core::IO::ModRangeHash::operator()(unsigned int, unsigned int) const` |  |
| 800355C4 | 0x50 | M | `get_hash_code__Q44PQRS4Core2IO7PropMapCFRC3Key` | `PQRS::Core::IO::PropMap::get_hash_code(const Key&) const` |  |
| 80035614 | 0x38 | M | `__cl__Q44PQRS4Core2IO7KeyHashCF3Key` | `PQRS::Core::IO::KeyHash::operator()(Key) const` |  |
| 8003564C | 0x30 | 91.7% | `__cl__Q44PQRS4Core2IO8CStrHashCFPCc` | `PQRS::Core::IO::CStrHash::operator()(const char*) const` | loop-alignment nop depends on the function's position in the object; code identical |
| 80035684 | 0xe4 | M | `HandleGroup__Q44PQRS4Core2IO11GroupLoaderFPQ44PQRS4Core2IO4NodeRb` | `PQRS::Core::IO::GroupLoader::HandleGroup(PQRS::Core::IO::Node*, bool&)` |  |
| 80035768 | 0xbc | M | `find__Q44PQRS4Core2IO8GroupMapFRC3Key` | `PQRS::Core::IO::GroupMap::find(const Key&)` |  |
| 80035824 | 0x3c | M | `__ct__Q44PQRS4Core2IO9GroupIterFRCQ44PQRS4Core2IO9GroupIter` | `PQRS::Core::IO::GroupIter::GroupIter(const PQRS::Core::IO::GroupIter&)` |  |
| 80035860 | 0x30 | M | `__ct__Q44PQRS4Core2IO9GroupIterFPQ44PQRS4Core2IO9GroupNodePPQ44PQRS4Core2IO9GroupNode` | `PQRS::Core::IO::GroupIter::GroupIter(PQRS::Core::IO::GroupNode*, PQRS::Core::IO::GroupNode**)` |  |
| 80035890 | 0x84 | M | `DoFindNode__Q44PQRS4Core2IO8GroupMapCFPQ44PQRS4Core2IO9GroupNodeRC3KeyUi` | `PQRS::Core::IO::GroupMap::DoFindNode(PQRS::Core::IO::GroupNode*, const Key&, unsigned int) const` |  |
| 80035914 | 0x4c | M | `compare__Q44PQRS4Core2IO8GroupMapCFRC3KeyUiPQ44PQRS4Core2IO9GroupNode` | `PQRS::Core::IO::GroupMap::compare(const Key&, unsigned int, PQRS::Core::IO::GroupNode*) const` |  |
| 80035960 | 0x8 | M | `__cl__Q44PQRS4Core2IO13GroupUseFirstCFRCQ44PQRS4Core2IO10GroupEntry` | `PQRS::Core::IO::GroupUseFirst::operator()(const PQRS::Core::IO::GroupEntry&) const` |  |
| 80035968 | 0x10 | M | `bucket_index__Q44PQRS4Core2IO8GroupMapCFRC3KeyUiUi` | `PQRS::Core::IO::GroupMap::bucket_index(const Key&, unsigned int, unsigned int) const` |  |
| 80035978 | 0x50 | M | `get_hash_code__Q44PQRS4Core2IO8GroupMapCFRC3Key` | `PQRS::Core::IO::GroupMap::get_hash_code(const Key&) const` |  |
| 800359C8 | 0x148 | M | `Load__Q44PQRS4Core2IO11GroupLoaderFPQ44PQRS4Core2IO5Group` | `PQRS::Core::IO::GroupLoader::Load(PQRS::Core::IO::Group*)` |  |
| 80035B10 | 0x10 | M | `empty__Q44PQRS4Core2IO8GroupMapCFv` | `PQRS::Core::IO::GroupMap::empty() const` |  |
| 80035B20 | 0x10 | M | `empty__Q44PQRS4Core2IO7PropMapCFv` | `PQRS::Core::IO::PropMap::empty() const` |  |
| 80035B30 | 0x10 | M | `__ct__Q44PQRS4Core2IO16PropertyListenerFv` | `PQRS::Core::IO::PropertyListener::PropertyListener()` |  |
| 80035C18 | 0x50 | M | `Reset__Q44PQRS4Core2IO9StringPtrFPQ25eastl6string` | `PQRS::Core::IO::StringPtr::Reset(eastl::string*)` |  |
| 80035C68 | 0x58 | M | `__ct__3KeyFPCc` | `Key::Key(const char*)` |  |
| 80035CC0 | 0x20 | M | `IsString__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsString() const` |  |
| 80035D2C | 0x4c | M | `__ct__Q44PQRS4Core2IO20BoolPropertyListenerFPb` | `PQRS::Core::IO::BoolPropertyListener::BoolPropertyListener(bool*)` |  |
| 80035D78 | 0x80 | M | `OnProperty__Q44PQRS4Core2IO20BoolPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::BoolPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 80035DF8 | 0x8 | M | `AsBool__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsBool() const` |  |
| 80035E00 | 0x14 | M | `IsBool__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsBool() const` |  |
| 80035E14 | 0x4c | M | `__ct__Q44PQRS4Core2IO21ColorPropertyListenerFP5Color` | `PQRS::Core::IO::ColorPropertyListener::ColorPropertyListener(Color*)` |  |
| 80035E60 | 0x8c | M | `OnProperty__Q44PQRS4Core2IO21ColorPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::ColorPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 80035EEC | 0x94 | M | `AsColor__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsColor() const` |  |
| 80035F80 | 0x14 | M | `IsColor__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsColor() const` |  |
| 80035F94 | 0x4c | M | `__ct__Q44PQRS4Core2IO21FloatPropertyListenerFPf` | `PQRS::Core::IO::FloatPropertyListener::FloatPropertyListener(float*)` |  |
| 80035FE0 | 0x80 | M | `OnProperty__Q44PQRS4Core2IO21FloatPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::FloatPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 80036060 | 0x64 | M | `AsFloat__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsFloat() const` |  |
| 800360C4 | 0x8 | M | `AsFloatRaw__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsFloatRaw() const` |  |
| 800360CC | 0x8 | M | `AsInt__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsInt() const` |  |
| 800360D4 | 0x14 | M | `IsInt__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsInt() const` |  |
| 800360E8 | 0x58 | M | `IsNumber__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsNumber() const` |  |
| 80036140 | 0x14 | M | `IsFloat__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsFloat() const` |  |
| 80036154 | 0x4c | M | `__ct__Q44PQRS4Core2IO25ScalarIntPropertyListenerFPi` | `PQRS::Core::IO::ScalarIntPropertyListener::ScalarIntPropertyListener(int*)` |  |
| 800361A0 | 0x8c | M | `OnProperty__Q44PQRS4Core2IO25ScalarIntPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::ScalarIntPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 800362AC | 0x4c | M | `__ct__Q44PQRS4Core2IO22StringPropertyListenerFPQ25eastl6string` | `PQRS::Core::IO::StringPropertyListener::StringPropertyListener(eastl::string*)` |  |
| 800362F8 | 0x84 | M | `OnProperty__Q44PQRS4Core2IO22StringPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::StringPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 8003637C | 0x4c | M | `__ct__Q44PQRS4Core2IO23WStringPropertyListenerFPQ25eastl7wstring` | `PQRS::Core::IO::WStringPropertyListener::WStringPropertyListener(eastl::wstring*)` |  |
| 800363C8 | 0x84 | M | `OnProperty__Q44PQRS4Core2IO23WStringPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::WStringPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 8003644C | 0x50 | M | `__as__Q25eastl7wstringFPCw` | `eastl::wstring::operator=(const wchar_t*)` |  |
| 8003649C | 0x2c | M | `WStrLen__5eastlFPCw` | `eastl::WStrLen(const wchar_t*)` |  |
| 800364C8 | 0x4 | M | `AsWString__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsWString() const` |  |
| 800364CC | 0x44 | M | `WStringData__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::WStringData() const` |  |
| 80036510 | 0x20 | M | `IsWideText__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsWideText() const` |  |
| 80036530 | 0x4c | M | `__ct__Q44PQRS4Core2IO20Vec3PropertyListenerFP7Vector4` | `PQRS::Core::IO::Vec3PropertyListener::Vec3PropertyListener(Vector4*)` |  |
| 8003657C | 0x9c | M | `OnProperty__Q44PQRS4Core2IO20Vec3PropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::Vec3PropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 80036618 | 0x10 | M | `AsVec3__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::AsVec3() const` |  |
| 80036628 | 0x14 | M | `IsVec3__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsVec3() const` |  |
| 8003663C | 0x4c | M | `__ct__Q44PQRS4Core2IO24RotationPropertyListenerFP4Quat` | `PQRS::Core::IO::RotationPropertyListener::RotationPropertyListener(Quat*)` |  |
| 80036688 | 0xd4 | M | `OnProperty__Q44PQRS4Core2IO24RotationPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::RotationPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 800367A4 | 0x4c | M | `__ct__Q44PQRS4Core2IO26StringHashPropertyListenerFPUi` | `PQRS::Core::IO::StringHashPropertyListener::StringHashPropertyListener(unsigned int*)` |  |
| 800367F0 | 0xd0 | M | `OnProperty__Q44PQRS4Core2IO26StringHashPropertyListenerFPQ44PQRS4Core2IO8Property` | `PQRS::Core::IO::StringHashPropertyListener::OnProperty(PQRS::Core::IO::Property*)` |  |
| 800368C0 | 0x4c | M | `__ct__Q44PQRS4Core2IO24GroupLoaderGroupListenerFPQ44PQRS4Core2IO11GroupLoader` | `PQRS::Core::IO::GroupLoaderGroupListener::GroupLoaderGroupListener(PQRS::Core::IO::GroupLoader*)` |  |
| 8003690C | 0x10 | M | `__ct__Q44PQRS4Core2IO13GroupListenerFv` | `PQRS::Core::IO::GroupListener::GroupListener()` |  |
| 8003691C | 0x8 | M | `OnGroup__Q44PQRS4Core2IO24GroupLoaderGroupListenerFPQ44PQRS4Core2IO5Group` | `PQRS::Core::IO::GroupLoaderGroupListener::OnGroup(PQRS::Core::IO::Group*)` |  |
| 80036A2C | 0x8 | M | `Get__Q44PQRS4Core2IO9StringPtrCFv` | `PQRS::Core::IO::StringPtr::Get() const` |  |
| 80036A34 | 0x8 | M | `Peek__Q44PQRS4Core2IO9StringPtrCFv` | `PQRS::Core::IO::StringPtr::Peek() const` |  |
| 80036FC4 | 0xc | M | `__ct__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::Value()` |  |
| 80036FD0 | 0x8c | M | `__ct__Q44PQRS4Core2IO5ValueFRCQ44PQRS4Core2IO5Value` | `PQRS::Core::IO::Value::Value(const PQRS::Core::IO::Value&)` |  |
| 8003705C | 0x1c | M | `__as__Q44PQRS4Core2IO5Raw12FRCQ44PQRS4Core2IO5Raw12` | `PQRS::Core::IO::Raw12::operator=(const PQRS::Core::IO::Raw12&)` |  |
| 80037078 | 0x20 | M | `IsWide__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsWide() const` |  |
| 80037098 | 0x24 | M | `IsNarrow__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsNarrow() const` |  |
| 800370BC | 0x54 | M | `__dt__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::~Value()` |  |
| 80037398 | 0x8c | M | `SetNarrow__Q44PQRS4Core2IO5ValueFPCci` | `PQRS::Core::IO::Value::SetNarrow(const char*, int)` |  |
| 80037424 | 0x80 | M | `SetWide__Q44PQRS4Core2IO5ValueFPCwi` | `PQRS::Core::IO::Value::SetWide(const wchar_t*, int)` |  |
| 800374A4 | 0x64 | M | `CopyNarrow__Q44PQRS4Core2IO5ValueFRCQ44PQRS4Core2IO5Value` | `PQRS::Core::IO::Value::CopyNarrow(const PQRS::Core::IO::Value&)` |  |
| 80037508 | 0x64 | M | `CopyWide__Q44PQRS4Core2IO5ValueFRCQ44PQRS4Core2IO5Value` | `PQRS::Core::IO::Value::CopyWide(const PQRS::Core::IO::Value&)` |  |
| 8003756C | 0x4c | M | `Clear__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::Clear()` |  |
| 800375B8 | 0x20 | M | `IsHeapNarrow__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsHeapNarrow() const` |  |
| 800375D8 | 0x14 | M | `IsHeapWide__Q44PQRS4Core2IO5ValueCFv` | `PQRS::Core::IO::Value::IsHeapWide() const` |  |
| 800375EC | 0x14 | M | `GetNarrowRefs__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::GetNarrowRefs()` |  |
| 80037600 | 0xc | M | `GetWideRefs__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::GetWideRefs()` |  |
| 8003760C | 0x18 | M | `SetNarrowRefs__Q44PQRS4Core2IO5ValueFUs` | `PQRS::Core::IO::Value::SetNarrowRefs(unsigned short)` |  |
| 80037624 | 0xc | M | `SetWideRefs__Q44PQRS4Core2IO5ValueFUs` | `PQRS::Core::IO::Value::SetWideRefs(unsigned short)` |  |
| 80037630 | 0x78 | M | `AddRef__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::AddRef()` |  |
| 800376A8 | 0x14 | M | `IsHeapWide__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::IsHeapWide()` |  |
| 800376BC | 0x20 | M | `IsHeapNarrow__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::IsHeapNarrow()` |  |
| 800376DC | 0xb8 | M | `Release__Q44PQRS4Core2IO5ValueFv` | `PQRS::Core::IO::Value::Release()` |  |
| 80041B34 | 0x58 | M | `__dt__Q44PQRS4Core2IO26StringHashPropertyListenerFv` | `PQRS::Core::IO::StringHashPropertyListener::~StringHashPropertyListener()` |  |
| 80041B8C | 0x10 | M | `__dl__Q44PQRS4Core2IO26StringHashPropertyListenerFPv` | `PQRS::Core::IO::StringHashPropertyListener::operator delete(void*)` |  |
| 80041B9C | 0x8 | M | `Free__Q44PQRS4Core2IO12ListenerPoolFPv` | `PQRS::Core::IO::ListenerPool::Free(void*)` |  |
| 80041BA4 | 0x58 | M | `__dt__Q44PQRS4Core2IO24GroupLoaderGroupListenerFv` | `PQRS::Core::IO::GroupLoaderGroupListener::~GroupLoaderGroupListener()` |  |
| 80041BFC | 0x10 | M | `__dl__Q44PQRS4Core2IO24GroupLoaderGroupListenerFPv` | `PQRS::Core::IO::GroupLoaderGroupListener::operator delete(void*)` |  |
| 80041C0C | 0x58 | M | `__dt__Q44PQRS4Core2IO24RotationPropertyListenerFv` | `PQRS::Core::IO::RotationPropertyListener::~RotationPropertyListener()` |  |
| 80041C64 | 0x10 | M | `__dl__Q44PQRS4Core2IO24RotationPropertyListenerFPv` | `PQRS::Core::IO::RotationPropertyListener::operator delete(void*)` |  |
| 80041C74 | 0x58 | M | `__dt__Q44PQRS4Core2IO20Vec3PropertyListenerFv` | `PQRS::Core::IO::Vec3PropertyListener::~Vec3PropertyListener()` |  |
| 80041CCC | 0x10 | M | `__dl__Q44PQRS4Core2IO20Vec3PropertyListenerFPv` | `PQRS::Core::IO::Vec3PropertyListener::operator delete(void*)` |  |
| 80041D44 | 0x58 | M | `__dt__Q44PQRS4Core2IO23WStringPropertyListenerFv` | `PQRS::Core::IO::WStringPropertyListener::~WStringPropertyListener()` |  |
| 80041D9C | 0x10 | M | `__dl__Q44PQRS4Core2IO23WStringPropertyListenerFPv` | `PQRS::Core::IO::WStringPropertyListener::operator delete(void*)` |  |
| 80041DAC | 0x58 | M | `__dt__Q44PQRS4Core2IO22StringPropertyListenerFv` | `PQRS::Core::IO::StringPropertyListener::~StringPropertyListener()` |  |
| 80041E04 | 0x10 | M | `__dl__Q44PQRS4Core2IO22StringPropertyListenerFPv` | `PQRS::Core::IO::StringPropertyListener::operator delete(void*)` |  |
| 80041E14 | 0x58 | M | `__dt__Q44PQRS4Core2IO25ScalarIntPropertyListenerFv` | `PQRS::Core::IO::ScalarIntPropertyListener::~ScalarIntPropertyListener()` |  |
| 80041E6C | 0x10 | M | `__dl__Q44PQRS4Core2IO25ScalarIntPropertyListenerFPv` | `PQRS::Core::IO::ScalarIntPropertyListener::operator delete(void*)` |  |
| 80041EE4 | 0x58 | M | `__dt__Q44PQRS4Core2IO21FloatPropertyListenerFv` | `PQRS::Core::IO::FloatPropertyListener::~FloatPropertyListener()` |  |
| 80041F3C | 0x10 | M | `__dl__Q44PQRS4Core2IO21FloatPropertyListenerFPv` | `PQRS::Core::IO::FloatPropertyListener::operator delete(void*)` |  |
| 80041F4C | 0x58 | M | `__dt__Q44PQRS4Core2IO21ColorPropertyListenerFv` | `PQRS::Core::IO::ColorPropertyListener::~ColorPropertyListener()` |  |
| 80041FA4 | 0x10 | M | `__dl__Q44PQRS4Core2IO21ColorPropertyListenerFPv` | `PQRS::Core::IO::ColorPropertyListener::operator delete(void*)` |  |
| 80041FB4 | 0x58 | M | `__dt__Q44PQRS4Core2IO20BoolPropertyListenerFv` | `PQRS::Core::IO::BoolPropertyListener::~BoolPropertyListener()` |  |
| 8004200C | 0x10 | M | `__dl__Q44PQRS4Core2IO20BoolPropertyListenerFPv` | `PQRS::Core::IO::BoolPropertyListener::operator delete(void*)` |  |
| 80045E64 | 0x38 | M | `__ct__39Ref<Q44PQRS4Data9LevelData10CameraData>FRC39Ref<Q44PQRS4Data9LevelData10CameraData>` | `Ref<PQRS::Data::LevelData::CameraData>::Ref(const Ref<PQRS::Data::LevelData::CameraData>&)` |  |
| 80045E9C | 0x14 | M | `AddRef__39Ref<Q44PQRS4Data9LevelData10CameraData>Fv` | `Ref<PQRS::Data::LevelData::CameraData>::AddRef()` |  |
| 80045F80 | 0x54 | M | `__dt__39Ref<Q44PQRS4Data9LevelData10CameraData>Fv` | `Ref<PQRS::Data::LevelData::CameraData>::~Ref()` |  |
| 80045FD4 | 0x14 | M | `Release__39Ref<Q44PQRS4Data9LevelData10CameraData>Fv` | `Ref<PQRS::Data::LevelData::CameraData>::Release()` |  |
| 800469AC | 0x38 | M | `__ct__35Ref<Q44PQRS4Data9LevelData7MiiData>FRC35Ref<Q44PQRS4Data9LevelData7MiiData>` | `Ref<PQRS::Data::LevelData::MiiData>::Ref(const Ref<PQRS::Data::LevelData::MiiData>&)` |  |
| 800469E4 | 0x14 | M | `AddRef__35Ref<Q44PQRS4Data9LevelData7MiiData>Fv` | `Ref<PQRS::Data::LevelData::MiiData>::AddRef()` |  |
| 80046AC8 | 0x54 | M | `__dt__35Ref<Q44PQRS4Data9LevelData7MiiData>Fv` | `Ref<PQRS::Data::LevelData::MiiData>::~Ref()` |  |
| 80046B1C | 0x14 | M | `Release__35Ref<Q44PQRS4Data9LevelData7MiiData>Fv` | `Ref<PQRS::Data::LevelData::MiiData>::Release()` |  |
| 80046F50 | 0x38 | M | `__ct__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>FRC42Ref<Q44PQRS4Data9LevelData13BuildZoneData>` | `Ref<PQRS::Data::LevelData::BuildZoneData>::Ref(const Ref<PQRS::Data::LevelData::BuildZoneData>&)` |  |
| 80046F88 | 0x14 | M | `AddRef__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>Fv` | `Ref<PQRS::Data::LevelData::BuildZoneData>::AddRef()` |  |
| 8004706C | 0x54 | M | `__dt__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>Fv` | `Ref<PQRS::Data::LevelData::BuildZoneData>::~Ref()` |  |
| 800470C0 | 0x14 | M | `Release__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>Fv` | `Ref<PQRS::Data::LevelData::BuildZoneData>::Release()` |  |
| 800474F4 | 0x38 | M | `__ct__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>FRC43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::Ref(const Ref<PQRS::Data::LevelData::GoalVolumeData>&)` |  |
| 8004752C | 0x14 | M | `AddRef__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>Fv` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::AddRef()` |  |
| 80047610 | 0x54 | M | `__dt__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>Fv` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::~Ref()` |  |
| 80047664 | 0x14 | M | `Release__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>Fv` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::Release()` |  |
| 80047A98 | 0x38 | M | `__ct__36Ref<Q44PQRS4Data9LevelData8PropData>FRC36Ref<Q44PQRS4Data9LevelData8PropData>` | `Ref<PQRS::Data::LevelData::PropData>::Ref(const Ref<PQRS::Data::LevelData::PropData>&)` |  |
| 80047AD0 | 0x14 | M | `AddRef__36Ref<Q44PQRS4Data9LevelData8PropData>Fv` | `Ref<PQRS::Data::LevelData::PropData>::AddRef()` |  |
| 80047BB4 | 0x54 | M | `__dt__36Ref<Q44PQRS4Data9LevelData8PropData>Fv` | `Ref<PQRS::Data::LevelData::PropData>::~Ref()` |  |
| 80047C08 | 0x14 | M | `Release__36Ref<Q44PQRS4Data9LevelData8PropData>Fv` | `Ref<PQRS::Data::LevelData::PropData>::Release()` |  |
| 8004803C | 0x38 | M | `__ct__37Ref<Q44PQRS4Data9LevelData9LightData>FRC37Ref<Q44PQRS4Data9LevelData9LightData>` | `Ref<PQRS::Data::LevelData::LightData>::Ref(const Ref<PQRS::Data::LevelData::LightData>&)` |  |
| 80048074 | 0x14 | M | `AddRef__37Ref<Q44PQRS4Data9LevelData9LightData>Fv` | `Ref<PQRS::Data::LevelData::LightData>::AddRef()` |  |
| 80048158 | 0x54 | M | `__dt__37Ref<Q44PQRS4Data9LevelData9LightData>Fv` | `Ref<PQRS::Data::LevelData::LightData>::~Ref()` |  |
| 800481AC | 0x14 | M | `Release__37Ref<Q44PQRS4Data9LevelData9LightData>Fv` | `Ref<PQRS::Data::LevelData::LightData>::Release()` |  |
| 800485E0 | 0x38 | M | `__ct__37Ref<Q44PQRS4Data9LevelData9PhaseData>FRC37Ref<Q44PQRS4Data9LevelData9PhaseData>` | `Ref<PQRS::Data::LevelData::PhaseData>::Ref(const Ref<PQRS::Data::LevelData::PhaseData>&)` |  |
| 80048618 | 0x14 | M | `AddRef__37Ref<Q44PQRS4Data9LevelData9PhaseData>Fv` | `Ref<PQRS::Data::LevelData::PhaseData>::AddRef()` |  |
| 800486FC | 0x54 | M | `__dt__37Ref<Q44PQRS4Data9LevelData9PhaseData>Fv` | `Ref<PQRS::Data::LevelData::PhaseData>::~Ref()` |  |
| 80048750 | 0x14 | M | `Release__37Ref<Q44PQRS4Data9LevelData9PhaseData>Fv` | `Ref<PQRS::Data::LevelData::PhaseData>::Release()` |  |
| 80048B84 | 0x38 | M | `__ct__34Ref<Q44PQRS4Data9LevelData6AiData>FRC34Ref<Q44PQRS4Data9LevelData6AiData>` | `Ref<PQRS::Data::LevelData::AiData>::Ref(const Ref<PQRS::Data::LevelData::AiData>&)` |  |
| 80048BBC | 0x14 | M | `AddRef__34Ref<Q44PQRS4Data9LevelData6AiData>Fv` | `Ref<PQRS::Data::LevelData::AiData>::AddRef()` |  |
| 80048CA0 | 0x54 | M | `__dt__34Ref<Q44PQRS4Data9LevelData6AiData>Fv` | `Ref<PQRS::Data::LevelData::AiData>::~Ref()` |  |
| 80048CF4 | 0x14 | M | `Release__34Ref<Q44PQRS4Data9LevelData6AiData>Fv` | `Ref<PQRS::Data::LevelData::AiData>::Release()` |  |
| 80049128 | 0x38 | M | `__ct__39Ref<Q44PQRS4Data9LevelData10EntPosData>FRC39Ref<Q44PQRS4Data9LevelData10EntPosData>` | `Ref<PQRS::Data::LevelData::EntPosData>::Ref(const Ref<PQRS::Data::LevelData::EntPosData>&)` |  |
| 80049160 | 0x14 | M | `AddRef__39Ref<Q44PQRS4Data9LevelData10EntPosData>Fv` | `Ref<PQRS::Data::LevelData::EntPosData>::AddRef()` |  |
| 80049244 | 0x54 | M | `__dt__39Ref<Q44PQRS4Data9LevelData10EntPosData>Fv` | `Ref<PQRS::Data::LevelData::EntPosData>::~Ref()` |  |
| 80049298 | 0x14 | M | `Release__39Ref<Q44PQRS4Data9LevelData10EntPosData>Fv` | `Ref<PQRS::Data::LevelData::EntPosData>::Release()` |  |
| 8004C9F4 | 0x68 | M | `__dt__Q34PQRS4Data14ArchetypeEntryFv` | `PQRS::Data::ArchetypeEntry::~ArchetypeEntry()` |  |
| 80062AB0 | 0x3c | M | `__ct__39Ref<Q44PQRS4Data9LevelData10CameraData>FPQ44PQRS4Data9LevelData10CameraDatab` | `Ref<PQRS::Data::LevelData::CameraData>::Ref(PQRS::Data::LevelData::CameraData*, bool)` |  |
| 80062AEC | 0x8 | M | `Get__37Ref<Q44PQRS4Data9LevelData9PhaseData>CFv` | `Ref<PQRS::Data::LevelData::PhaseData>::Get() const` |  |
| 80062EE0 | 0x6c | M | `push_back__Q25eastl62vector<34Ref<Q44PQRS4Data9LevelData6AiData>,Q24PQRS9Allocator>FRC34Ref<Q44PQRS4Data9LevelData6AiData>` | `eastl::vector<Ref<PQRS::Data::LevelData::AiData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::AiData>&)` |  |
| 80062F4C | 0x8 | M | `Get__34Ref<Q44PQRS4Data9LevelData6AiData>CFv` | `Ref<PQRS::Data::LevelData::AiData>::Get() const` |  |
| 8006333C | 0x8 | M | `Get__39Ref<Q44PQRS4Data9LevelData10CameraData>CFv` | `Ref<PQRS::Data::LevelData::CameraData>::Get() const` |  |
| 800633BC | 0x6c | M | `push_back__Q25eastl65vector<37Ref<Q44PQRS4Data9LevelData9PhaseData>,Q24PQRS9Allocator>FRC37Ref<Q44PQRS4Data9LevelData9PhaseData>` | `eastl::vector<Ref<PQRS::Data::LevelData::PhaseData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::PhaseData>&)` |  |
| 80063428 | 0x3c | M | `__ct__37Ref<Q44PQRS4Data9LevelData9PhaseData>FPQ44PQRS4Data9LevelData9PhaseDatab` | `Ref<PQRS::Data::LevelData::PhaseData>::Ref(PQRS::Data::LevelData::PhaseData*, bool)` |  |
| 800648B4 | 0x6c | M | `push_back__Q25eastl63vector<35Ref<Q44PQRS4Data9LevelData7MiiData>,Q24PQRS9Allocator>FRC35Ref<Q44PQRS4Data9LevelData7MiiData>` | `eastl::vector<Ref<PQRS::Data::LevelData::MiiData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::MiiData>&)` |  |
| 80064920 | 0x8 | M | `Get__35Ref<Q44PQRS4Data9LevelData7MiiData>CFv` | `Ref<PQRS::Data::LevelData::MiiData>::Get() const` |  |
| 800690EC | 0x6c | M | `push_back__Q25eastl67vector<39Ref<Q44PQRS4Data9LevelData10EntPosData>,Q24PQRS9Allocator>FRC39Ref<Q44PQRS4Data9LevelData10EntPosData>` | `eastl::vector<Ref<PQRS::Data::LevelData::EntPosData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::EntPosData>&)` |  |
| 80069D58 | 0x6c | M | `push_back__Q25eastl64vector<36Ref<Q44PQRS4Data9LevelData8PropData>,Q24PQRS9Allocator>FRC36Ref<Q44PQRS4Data9LevelData8PropData>` | `eastl::vector<Ref<PQRS::Data::LevelData::PropData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::PropData>&)` |  |
| 8006A108 | 0x6c | M | `push_back__Q25eastl71vector<43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>,Q24PQRS9Allocator>FRC43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>` | `eastl::vector<Ref<PQRS::Data::LevelData::GoalVolumeData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::GoalVolumeData>&)` |  |
| 8006A174 | 0x3c | M | `__ct__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>FPQ44PQRS4Data9LevelData14GoalVolumeDatab` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::Ref(PQRS::Data::LevelData::GoalVolumeData*, bool)` |  |
| 80096A78 | 0x8 | M | `Get__36Ref<Q44PQRS4Data9LevelData8PropData>CFv` | `Ref<PQRS::Data::LevelData::PropData>::Get() const` |  |
| 80096AD0 | 0x3c | M | `__ct__36Ref<Q44PQRS4Data9LevelData8PropData>FPQ44PQRS4Data9LevelData8PropDatab` | `Ref<PQRS::Data::LevelData::PropData>::Ref(PQRS::Data::LevelData::PropData*, bool)` |  |
| 80096D64 | 0x3c | M | `__ct__35Ref<Q44PQRS4Data9LevelData7MiiData>FPQ44PQRS4Data9LevelData7MiiDatab` | `Ref<PQRS::Data::LevelData::MiiData>::Ref(PQRS::Data::LevelData::MiiData*, bool)` |  |
| 80096F00 | 0x8 | M | `Get__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>CFv` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::Get() const` |  |
| 801115C4 | 0xa8 | ctx | `LoadMii__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadMii(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | string/tag or bulk-TU data offsets only |
| 8011166C | 0x14 | M | `IsValid__35Ref<Q44PQRS4Data9LevelData7MiiData>CFv` | `Ref<PQRS::Data::LevelData::MiiData>::IsValid() const` |  |
| 80111680 | 0xb4 | ctx | `LoadBuildZone__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadBuildZone(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | string/tag or bulk-TU data offsets only |
| 80111734 | 0x6c | M | `push_back__Q25eastl70vector<42Ref<Q44PQRS4Data9LevelData13BuildZoneData>,Q24PQRS9Allocator>FRC42Ref<Q44PQRS4Data9LevelData13BuildZoneData>` | `eastl::vector<Ref<PQRS::Data::LevelData::BuildZoneData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::BuildZoneData>&)` |  |
| 801117A0 | 0x8 | M | `Get__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>CFv` | `Ref<PQRS::Data::LevelData::BuildZoneData>::Get() const` |  |
| 801117A8 | 0x14 | M | `IsValid__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>CFv` | `Ref<PQRS::Data::LevelData::BuildZoneData>::IsValid() const` |  |
| 801117BC | 0x3c | M | `__ct__42Ref<Q44PQRS4Data9LevelData13BuildZoneData>FPQ44PQRS4Data9LevelData13BuildZoneDatab` | `Ref<PQRS::Data::LevelData::BuildZoneData>::Ref(PQRS::Data::LevelData::BuildZoneData*, bool)` |  |
| 801117F8 | 0xb4 | ctx | `LoadGoalVolume__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadGoalVolume(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | string/tag or bulk-TU data offsets only |
| 801118AC | 0x14 | M | `IsValid__43Ref<Q44PQRS4Data9LevelData14GoalVolumeData>CFv` | `Ref<PQRS::Data::LevelData::GoalVolumeData>::IsValid() const` |  |
| 80111A28 | 0xa8 | ctx | `LoadAi__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadAi(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | string/tag or bulk-TU data offsets only |
| 80111AD0 | 0x14 | M | `IsValid__34Ref<Q44PQRS4Data9LevelData6AiData>CFv` | `Ref<PQRS::Data::LevelData::AiData>::IsValid() const` |  |
| 80111AE4 | 0x3c | M | `__ct__34Ref<Q44PQRS4Data9LevelData6AiData>FPQ44PQRS4Data9LevelData6AiDatab` | `Ref<PQRS::Data::LevelData::AiData>::Ref(PQRS::Data::LevelData::AiData*, bool)` |  |
| 80111B20 | 0x12c | ctx | `LoadPreview__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadPreview(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | string/tag or bulk-TU data offsets only |
| 80111C4C | 0x264 | 99.5% | `LoadRuleChild__Q34PQRS4Data9LevelDataFPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Groupb` | `PQRS::Data::LevelData::LoadRuleChild(PQRS::Data::LevelFile*, PQRS::Core::IO::Group*, bool)` | only the bulk-TU base symbol and uniform key offsets differ (ctx-equivalent) |
| 80111EB0 | 0x300 | 99.4% | `LoadGlobal__Q34PQRS4Data9LevelDataFPQ44PQRS4Core2IO4NodePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadGlobal(PQRS::Core::IO::Node*, PQRS::Core::IO::Group*)` | only the bulk-TU base symbol and uniform key offsets differ (ctx-equivalent) |
| 801121B0 | 0x508 | 99.2% | `Load__Q34PQRS4Data9LevelDataFPQ34PQRS4Data11LevelHeaderPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::Load(PQRS::Data::LevelHeader*, PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` | base symbols/uniform offsets plus an r29/r30 swap of the .bss vs .data base registers |
| 801126B8 | 0x8 | M | `Get__39Ref<Q44PQRS4Data9LevelData10EntPosData>CFv` | `Ref<PQRS::Data::LevelData::EntPosData>::Get() const` |  |
| 801126C0 | 0x3c | M | `__ct__39Ref<Q44PQRS4Data9LevelData10EntPosData>FPQ44PQRS4Data9LevelData10EntPosDatab` | `Ref<PQRS::Data::LevelData::EntPosData>::Ref(PQRS::Data::LevelData::EntPosData*, bool)` |  |
| 801126FC | 0x8 | M | `Get__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>CFv` | `Ref<PQRS::Data::LevelData::ColorWheelData>::Get() const` |  |
| 80112704 | 0x50 | M | `__as__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>FPQ44PQRS4Data9LevelData14ColorWheelData` | `Ref<PQRS::Data::LevelData::ColorWheelData>::operator=(PQRS::Data::LevelData::ColorWheelData*)` |  |
| 80112754 | 0x3c | M | `__ct__43Ref<Q44PQRS4Data9LevelData14ColorWheelData>FPQ44PQRS4Data9LevelData14ColorWheelDatab` | `Ref<PQRS::Data::LevelData::ColorWheelData>::Ref(PQRS::Data::LevelData::ColorWheelData*, bool)` |  |
| 80112790 | 0x6c | M | `push_back__Q25eastl65vector<37Ref<Q44PQRS4Data9LevelData9LightData>,Q24PQRS9Allocator>FRC37Ref<Q44PQRS4Data9LevelData9LightData>` | `eastl::vector<Ref<PQRS::Data::LevelData::LightData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::LightData>&)` |  |
| 801127FC | 0x8 | M | `Get__37Ref<Q44PQRS4Data9LevelData9LightData>CFv` | `Ref<PQRS::Data::LevelData::LightData>::Get() const` |  |
| 80112804 | 0x3c | M | `__ct__37Ref<Q44PQRS4Data9LevelData9LightData>FPQ44PQRS4Data9LevelData9LightDatab` | `Ref<PQRS::Data::LevelData::LightData>::Ref(PQRS::Data::LevelData::LightData*, bool)` |  |
| 80112840 | 0x6c | M | `push_back__Q25eastl67vector<39Ref<Q44PQRS4Data9LevelData10CameraData>,Q24PQRS9Allocator>FRC39Ref<Q44PQRS4Data9LevelData10CameraData>` | `eastl::vector<Ref<PQRS::Data::LevelData::CameraData>, PQRS::Allocator>::push_back(const Ref<PQRS::Data::LevelData::CameraData>&)` |  |
| 801128AC | 0x144 | M | `LoadGameLevel__Q34PQRS4Data9LevelDataFPQ34PQRS4Data11LevelHeaderPQ34PQRS4Data9LevelFilePQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelData::LoadGameLevel(PQRS::Data::LevelHeader*, PQRS::Data::LevelFile*, PQRS::Core::IO::Group*)` |  |
| 801129F0 | 0x8 | M | `GetVariant__Q34PQRS4Data11LevelHeaderCFv` | `PQRS::Data::LevelHeader::GetVariant() const` |  |
| 801129F8 | 0x54 | ctx | `__ct__Q34PQRS4Data9LevelFileFPQ34PQRS4Data11LevelHeader` | `PQRS::Data::LevelFile::LevelFile(PQRS::Data::LevelHeader*)` | string/tag or bulk-TU data offsets only |
| 80112A4C | 0x30 | M | `__ct__Q25eastl49vector<PQ34PQRS4Data9LevelData,Q24PQRS9Allocator>Fv` | `eastl::vector<PQRS::Data::LevelData*, PQRS::Allocator>::vector()` |  |
| 80112A7C | 0x4c | ctx | `__ct__Q25eastl53VectorBase<PQ34PQRS4Data9LevelData,Q24PQRS9Allocator>Fv` | `eastl::VectorBase<PQRS::Data::LevelData*, PQRS::Allocator>::VectorBase()` | string/tag or bulk-TU data offsets only |
| 80112AC8 | 0x1d4 | 99.3% | `Load__Q34PQRS4Data9LevelFileFPQ44PQRS4Core2IO5Group` | `PQRS::Data::LevelFile::Load(PQRS::Core::IO::Group*)` | only the bulk-TU base symbols and uniform offsets differ (ctx-equivalent) |
| 80112C9C | 0x6c | M | `push_back__Q25eastl49vector<PQ34PQRS4Data9LevelData,Q24PQRS9Allocator>FRCPQ34PQRS4Data9LevelData` | `eastl::vector<PQRS::Data::LevelData*, PQRS::Allocator>::push_back(PQRS::Data::LevelData* const&)` |  |
| 80112D08 | 0x2c | M | `insert__Q34PQRS4Data12ArchetypeMapFRCQ34PQRS4Data14ArchetypeEntry` | `PQRS::Data::ArchetypeMap::insert(const PQRS::Data::ArchetypeEntry&)` |  |
| 80112D34 | 0x48 | M | `__ct__Q34PQRS4Data14ArchetypeEntryFRCQ25eastl6stringRC31RefPtr<Q24PQRS14BlockArchetype>` | `PQRS::Data::ArchetypeEntry::ArchetypeEntry(const eastl::string&, const RefPtr<PQRS::BlockArchetype>&)` |  |
| 80113D48 | 0x58 | M | `__dt__Q44PQRS4Data9LevelData9LevelGridFv` | `PQRS::Data::LevelData::LevelGrid::~LevelGrid()` |  |
| 80113E00 | 0x60 | ctx | `__ct__Q44PQRS4Data9LevelData9LevelGridFv` | `PQRS::Data::LevelData::LevelGrid::LevelGrid()` | string/tag or bulk-TU data offsets only |

## Class layouts

### `PQRS::Core::IO::Value` (0x10)
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | s32 | m_type | every accessor | [V] |
| 0x04 | union (12 bytes) | m_data | accessors; copied as one 12-byte struct (`Raw12`, `__as__` 0x8003705C) | [V] |

Type codes [V] (from the accessors): 1 bool, 2 int, 3 float, 4 vec3 (3 floats), 5 color
(u32), 6/7 heap narrow string (pointer to chars, u16 refcount just before them; 7 is the
owning form), 8/9 inline narrow string (up to 11 chars in m_data; `SetNarrow` picks 8 or
9), 10 inline wide string, 11 heap wide string. `wchar_t` is 16-bit. `IsNumber` accepts 2
and 3; `AsFloat` converts an int. `IsString` is any of 6-9.

### `Key` (0x20 in the static tables: 0x14 object + 0xC destructor-chain record)
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | Value | m_value | ctors, `operator==` (strcmp of both as C strings) | [V] |
| 0x10 | StringPtr (eastl::string*) | m_str | dtor, `GetString` builds it on demand; copy ctor does not copy it | [V] |

### `PQRS::Core::IO::Node` / `Group` / `Property`
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | vtable* | | virtual calls | [V] |
| 0x04 | Key | m_name | `GetName` 0x800333F4 returns this+4 | [V] |
| 0x18 | Node* | m_18 (probably parent or prev) | layout only | [I] |
| 0x1C | Node* | m_next | `Next` 0x80033918 | [V] |
| 0x20 | Node* (Group) | m_firstChild | `FirstChild` 0x80034318 | [V] |
| 0x20 | Value (Property) | m_value | `GetValue` (vt+0x38) returns this+0x20 | [V] |

Node vtable [V]: +0x08 dtor, +0x10 IsEmpty, +0x14 IsProperty, +0x1C IsGroup, +0x20 AsGroup,
+0x28 AsProperty, +0x38 GetValue (Property), +0x3C SetValue (Property). Group lookup helpers:
`ChildCount` 0x80033710, `GetChild(i)` 0x80033794, `FindChild(key, n)` 0x80033894,
`FindChildIndex(key, start)` 0x800339BC (-1 if none), `FindProperty(key, n)` 0x80033A50,
`GetValue(key, n)` 0x80033BA0. The lookups return an "empty" node rather than null when
absent [I: the callers test `IsGroup`/`IsEmpty`/the Value type instead of null].

### `PQRS::Core::IO::GroupLoader` (0x40)
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | eastl::hash_map<Key, PropertyListener*> | m_props | `HandleProperty`, `Add*` | [V] |
| 0x20 | eastl::hash_map<Key, GroupListener*> | m_groups | `HandleGroup`, `AddGroup` | [V] |

Hash map [V]: +0 functor bytes, +4 buckets, +8 bucket count, +0xC element count, +0x10
rehash policy, +0x1C allocator; FNV-1a of the key's C string (`CStrHash` 0x8003564C),
node = {key 0x14, value 4, next}. Listeners are 8 bytes (vtable, field pointer), allocated
from one fixed pool (`g_listenerPool` 0x805EB198).

### `PQRS::Data::LevelFile` (0x30)
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | LevelHeader* | m_header | ctor, `LevelFile::Load` passes it to `LevelData::Load` | [V] |
| 0x04 | hash_map<string, RefPtr<BlockArchetype>> (0x1C) | m_archetypes | ctor (allocator name "EASTL map", 0x80579708), `Load` inserts `def` groups | [V] |
| 0x20 | eastl::vector<LevelData*> | m_levels | ctor, `Load` push_back | [V] |

### `PQRS::Data::LevelHeader` (0xD4)
| 0xD0 | s32 | m_variant | `GetVariant` 0x801129F0; chooses the `game_level` group | [V] |

### `PQRS::Data::LevelData` (0x170)
| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x00 | vector<RefPtr<BlockData>> | m_blocks | `ent` handler, layout pass | [V] |
| 0x10 | vector<RefPtr<BlockData>> | m_previewBlocks | `LoadPreview` | [V] |
| 0x20 | vector<Ref<BuildZoneData>> | m_buildZones | `LoadBuildZone` | [V] |
| 0x30 | vector<Ref<MiiData>> | m_miis | `LoadMii` | [V] |
| 0x40 | rule list (0x10) | m_setupRules | AddSetupRule 0x801118C0 | [I] |
| 0x50 | rule list (0x10) | m_medalRules | AddMedalRule 0x80111974 | [I] |
| 0x60 | vector<Ref<GoalVolumeData>> | m_goalVolumes | `LoadGoalVolume` | [V] |
| 0x70 | vector<Ref<AiData>> | m_ai | `LoadAi` | [V] |
| 0x80 | vector<Ref<EntPosData>> | m_entPos | `ent_pos` | [V] |
| 0x90 | SpawnMax | m_spawnMax | `spawn_max` | [V] |
| 0xA8 | vector<Ref<PropData>> | m_props | `prop` | [V] |
| 0xB8 | vector<Ref<LightData>> | m_lights | `light` | [V] |
| 0xC8 | vector<Ref<CameraData>> | m_cameras | `story_camera` | [V] |
| 0xD8 | FogData | m_fog | `fog` | [V] |
| 0xF0 | Ref<ColorWheelData> | m_colorWheel | `color_wheel` | [V] |
| 0xF4 | vector<Ref<PhaseData>> | m_phases | `phase` (LoadRuleChild) | [V] |
| 0x104 | s32 | m_initialPhase | global_level `initial_phase` | [V] |
| 0x108 | eastl::string | m_victoryMovie | `victory_movie` / `name` | [V] |
| 0x118 | s32 | m_viewports | `viewports` | [V] |
| 0x11C | s32 | m_startToolId | `start_tool_id`; zeroed by `Load` | [V] |
| 0x120 | s32 | m_miiPenWidth | `mii_pen_width` | [V] |
| 0x124 | s32 | m_miiPenLength | `mii_pen_length` | [V] |
| 0x128 | f32 | m_miiPenXOffset | `mii_pen_x_offset` | [V] |
| 0x12C | f32 | m_miiPenZOffset | `mii_pen_z_offset` | [V] |
| 0x131 | bool | m_hasFog | set by `fog`, cleared by `Load` | [V] |
| 0x134 | f32 | m_floatHeight | `float_height` | [V] |
| 0x140 | Vector4 | m_worldOffset | `world_offset`; zeroed by `Load`; the layout pass writes the half-cell offset here (docs/levels.md) | [V] |
| 0x150 | Vector4 | m_goalVolumeCenterRef | `goal_volume_center_ref` | [V] |
| 0x160 | bool | m_disableRules | `disable_rules` | [V] |
| 0x164 | f32 | m_cheerleaderScale | `cheerleader_scale` | [V] |
| 0x168 | s32 | m_scoreAudioThreshold | `score_audio_threshold` | [V] |
| 0x16C | s32 | m_scoreAudioIncrement | `score_audio_increment` | [V] |

The record sizes (from `new`): CameraData 0x70, PropData 0x80, LightData 0x40,
ColorWheelData 0x90, EntPosData 0x30, MiiData 0xB0, BuildZoneData 0x24, GoalVolumeData
0x50, AiData 0x38, PhaseData 0x8C, BlockArchetype 0x3C, BlockData 0x80 [V].

### `LevelData::LevelGrid` (8; the layout pass's scratch grid)
| 0x00 | u8* | m_cells | 101*31*201 = 0x99A53 bytes, tag `PQRS::Data::LevelData::LevelGrid::HeapMem`, memset 0 | [V] |
| 0x04 | u8 | m_scratch | returned by `Cell` for x>100, y>30 or z>200 | [V] |

`Cell(x, y, z)` = `m_cells + x*6231 + y*201 + z` [V, read in the disassembly]; negative
indices are not checked.

## For mods

- **Where levels are read.** `LevelFile::Load` (0x80112AC8; called by
  `LevelBuffer::LoadLevel`) walks the top-level groups: `def` → archetype by `name`,
  `level` → `new LevelData` + `LevelData::Load` (0x801121B0) + push to `m_levels`.
  `LevelData::LoadFileInto` (0x80113084, not decompiled) is the other entry. Hooking
  `LevelData::Load` after it returns gives a fully-populated `LevelData` to edit (field
  table above); hooking before lets a mod rewrite the `Group` tree.
- **Section dispatch.** `LevelData::Load` checks each child group's name against static
  keys and calls the handler; unknown names are ignored. A mod section with a new name
  needs either a hook on `LevelData::Load` (scan `g` for your own group with
  `Group::FindChild`/`GetValue`) or a wrapper that calls the original first.
- **Global settings.** `LoadGlobal` (0x80111EB0) reads optional, type-checked fields; a
  wrong type silently keeps the default. Defaults are whatever `LevelData`'s ctor
  (0x8010F510) set, except `m_startToolId`, `m_hasFog` and `m_worldOffset`, which `Load`
  resets.
- **Rules.** `phase`, `level_setup_rule`, `award_medal_rule` directly under `level` are
  skipped when the level has any `game_level`; then the `game_level` chosen by
  `LevelHeader::m_variant` (+0xD0) is read with the same handler (`LoadGameLevel`). The
  rule id string goes to `AddSetupRule`/`AddMedalRule` (factory 0x80110788).
- **Reading your own data.** `GroupLoader` is a reusable typed reader: `Add<Type>(key,
  &field)` then `Load(group)`; it fails only when a listener rejects a value's type (or a
  child is neither property nor group). Types: Bool, Color, Float (int or float), ScalarInt
  (int or float, truncated), String, WString, Vec3, Rotation (vec3 in **degrees** → Quat),
  StringHash (int, or `HashString(s, 0)` of a string), Group (nested GroupLoader).
- **Keys** are compared by `strcmp` of the name; constructing a `Key("name")` works at
  runtime. The game's own keys are static objects at 0x805F295C + 0x20*i (726 found; the
  `ent` key is 0x805F297C, `level_preview` 0x805F313C, `world_offset` 0x805F4B5C).
- **Layout grid.** Blocks come from `LoadLayout` (0x801133D0, not decompiled; behaviour
  in docs/levels.md). Hard limit: x ≤ 100, layers ≤ 30, z ≤ 200 (`LevelGrid::Cell`).

## Open questions

- `LoadLayout` (0x8C8 bytes), `LoadFileInto` (0x80113084), `OpenAndLoad` (0x80112DF8),
  `PQRS::LevelBuffer` (0x8001D4DC) and `IO::OpenReader` (0x80038D84) were not attempted
  (time). The bison parser is `fn_8003DBCC` (0x12DC bytes, `PQRS::Core::IO::yyparse` per
  its allocation tags) with a helper at 0x8003D7A4; not named in the names file because
  its signature is unknown.
- The small layout helpers 0x80113248-0x80113394 (a vector `size`/`operator[]` at
  LevelData+0x20?, a map lookup returning `RefPtr<BlockArchetype>` or null at 0x801132A0)
  are understood but not written.
- `Node+0x18` (parent or previous sibling?) and the virtuals +0x18/+0x30/+0x34 are unknown.
- The `ArchetypeMap` insert result is 8 bytes on the stack in the original, so EASTL's
  `pair<iterator,bool>` here has a one-word iterator; modelled as {node, bool}, non-POD.
- What `LevelData`'s ctor initialises (defaults for the global fields).

## Tooling notes

- Bulk-TU static data: the keys are file-static in one large original TU, so any
  function using two bases (`.bss` keys and `.data` strings) can only reach "ctx-
  equivalent" percentages; match.py could treat "every differing operand is a base symbol
  or a constant offset from one" as ctx.
- Literal rule: a `""` in `.sdata` (r13-relative in the original) is not accepted.
- Loop-alignment `nop`s depend on the function's offset in the object, so a function
  can be code-identical and still score < 100%.
- dtk sometimes merges a branch stub with the next function (0x80113DC0/0x80113DC4,
  0x80113248/0x80113250), which leaves no address for the real function.
- Cross-agent names: several callees (Vector4, Allocator, RefPtr<BlockData>, RefCounted)
  were already named by blocks/tools; I adopted theirs. `--check-names` reports 0
  conflicts at the end.
