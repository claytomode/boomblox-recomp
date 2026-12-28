# Tools: decomp notes

The player tools and the throw pipeline: `Tool`, `ProjectileTool`, `ThrowProjectileTool`,
the swing detector (`SwingState`, `ThrowProcessor`, `History<T,N>`), the strength tracker,
`ToolData::CreateTool` and the small tool classes it builds (`HoseTool`, `ColorWheelTool`,
`ConstraintTool`). Code: `decomp/src/tools/*.cpp`, layouts: `decomp/include/tools.h`,
names: `decomp/names/tools.txt`. Check with `python3 tools/decomp/match.py tools`.

Tags follow `decomp/README.md`: a function is [V] when it is M or ctx; a field offset and
width are [V] when a matched function reads or writes it. Names and meanings are [I]
unless a string in the binary or a data key gives them.

## Result

148 functions compiled and diffed: **136 M (4 of them ctx), 8 unmatched**. All with the
default flags (`Wii/1.0RC1 -O4,p -inline off -fp_contract on`), except `SwingState::Step`
(`swingstep.cpp`, first line `// match-compiler: GC/3.0a5.2`).

Counting ctx separately: 132 M, 4 ctx, 12 not exact, of which:
- 3 are exact apart from things the tool cannot pair: `CreateTool` (99.7%, string offsets
  shifted 4 bytes by literal alignment in a bulk TU), `GetThrowParams` (48.8%, dtk merged
  it with the function it tail-calls; the real 8 bytes are exact), and the ctx ones.
- 5 are pure scheduling/register-order: `SpawnProjectiles` 98.8%, `History<f,16>::Count`
  98.5%, `GetMinMax` 97.7% (one extra loop-alignment `nop` from every compiler),
  `Tool::GetPointer` 81.8%, `Tool::GetPlayer` 85.7%.
- 1 real gap: `RefuseUse` 49.1% (the original copies a local char array bytewise).

| File | Contents |
|---|---|
| `tool.cpp` | Tool base: dtor, input thunks, empty virtuals, getters |
| `projectiletool.cpp` | ProjectileTool ctor/dtor, Init/Shutdown, charge, release, spawn |
| `throwtool.cpp` | ThrowProjectileTool, ThrowStrengthTracker, ThrowSample list helpers |
| `processor.cpp` | SwingState (all but Step), ThrowProcessor |
| `swingstep.cpp` | SwingState::Step (GC/3.0a5.2) |
| `createtool.cpp` | ToolData::CreateTool, HoseTool, ColorWheelTool, ConstraintTool ctor/dtor |

## Functions

| Address | Mangled | Demangled | Size | Verdict | Notes |
|---|---|---|---|---|---|
| 800F9A18 | `GetLastGrade__19ThrowProjectileToolCFv` | ThrowProjectileTool::GetLastGrade | 0x8 | M |  |
| 80126878 | `CreateTool__8ToolDataFP8InputHubP11ToolContextP9ToolOwner` | ToolData::CreateTool | 0x3b4 | 99.7% | Tag strings land 4 bytes off (bulk-TU 8-byte literal alignment); code otherwise exact |
| 80126C2C | `Init__4ToolFv` | Tool::Init | 0x4 | M |  |
| 8014E9D4 | `GetOwner__4ToolFv` | Tool::GetOwner | 0x8 | M |  |
| 80151504 | `__ct__14ColorWheelToolFP8InputHubiP9ToolOwnerP8ToolData` | ColorWheelTool::ColorWheelTool | 0x3c | M |  |
| 80151540 | `__dt__14ColorWheelToolFv` | ColorWheelTool::~ColorWheelTool | 0x58 | M |  |
| 80151884 | `__ct__14ConstraintToolFP8InputHubiP9ToolOwnerP8ToolData` | ConstraintTool::ConstraintTool | 0xb4 | M |  |
| 80151938 | `__dt__14ConstraintToolFv` | ConstraintTool::~ConstraintTool | 0xa4 | M |  |
| 80156234 | `__ct__8HoseToolFP8InputHubiP9ToolOwnerP8ToolData` | HoseTool::HoseTool | 0x3c | M |  |
| 80156270 | `__dt__8HoseToolFv` | HoseTool::~HoseTool | 0x58 | M |  |
| 80156388 | `__ct__14ProjectileToolFP8InputHubiP9ToolOwnerP8ToolData` | ProjectileTool::ProjectileTool | 0x74 | M |  |
| 801563FC | `__dt__14ProjectileToolFv` | ProjectileTool::~ProjectileTool | 0x80 | M |  |
| 8015647C | `Init__14ProjectileToolFv` | ProjectileTool::Init | 0xec | ctx | Addresses alloc-tag string |
| 80156568 | `Shutdown__14ProjectileToolFv` | ProjectileTool::Shutdown | 0x15c | M |  |
| 801566C4 | `SetHeld__12ProjectileOwnerFb` | ProjectileOwner::SetHeld | 0x8 | M |  |
| 801566CC | `Update__14ProjectileToolFv` | ProjectileTool::Update | 0x34 | M |  |
| 801567B0 | `Render__14ProjectileToolFv` | ProjectileTool::Render | 0x4 | M |  |
| 801567B4 | `SpawnProjectiles__14ProjectileToolFP14ProjectileSpeci` | ProjectileTool::SpawnProjectiles | 0x104 | 98.8% | Two registers swapped (r29/r30); for-loop and while variants tried |
| 80156AFC | `GetProjectileData__14ProjectileToolFv` | ProjectileTool::GetProjectileData | 0x8 | M |  |
| 80156EC0 | `vfB0__14ProjectileToolFv` | ProjectileTool::vfB0 | 0x5c | M |  |
| 80156F1C | `PlayFireSound__14ProjectileToolFv` | ProjectileTool::PlayFireSound | 0x5c | M |  |
| 80156F78 | `BeginCharge__14ProjectileToolFv` | ProjectileTool::BeginCharge | 0x90 | M |  |
| 80157008 | `HasCharges__14ProjectileToolFv` | ProjectileTool::HasCharges | 0x14 | M |  |
| 801573CC | `ThunkB0__14ProjectileToolFv` | ProjectileTool::ThunkB0 | 0x10 | M |  |
| 801574DC | `Reset__14ProjectileToolFv` | ProjectileTool::Reset | 0x34 | M |  |
| 801576C4 | `OnActivateHeld__14ProjectileToolFf` | ProjectileTool::OnActivateHeld | 0xa0 | M |  |
| 801579F8 | `vf84__14ProjectileToolFv` | ProjectileTool::vf84 | 0x48 | M |  |
| 80157A40 | `OnActivateReleased__14ProjectileToolFbf` | ProjectileTool::OnActivateReleased | 0x54 | M |  |
| 80157E74 | `UpdateBusy__14ProjectileToolFv` | ProjectileTool::UpdateBusy | 0x3c | M |  |
| 80157EB0 | `__ct__10SwingStateFi` | SwingState::SwingState | 0x60 | M |  |
| 80157F10 | `IsState__10SwingStateFi` | SwingState::IsState | 0x14 | M |  |
| 80157F24 | `GetStrength__10SwingStateFv` | SwingState::GetStrength | 0x6c | M |  |
| 80157F90 | `ClearFalloff__10SwingStateFv` | SwingState::ClearFalloff | 0x18 | M |  |
| 80157FA8 | `Reset__10SwingStateFi` | SwingState::Reset | 0x58 | M |  |
| 80158000 | `Decay__10SwingStateFPC7Vector4PC11SwingParamsPf` | SwingState::Decay | 0x84 | M |  |
| 80158084 | `Accumulate__10SwingStateFPC7Vector4PC7Vector4PC11SwingParamsPff` | SwingState::Accumulate | 0x5c | M |  |
| 801580E0 | `IsSwinging__10SwingStateFv` | SwingState::IsSwinging | 0x14 | M |  |
| 801580F4 | `Step__10SwingStateFP11ThrowSamplePC11SwingParams` | SwingState::Step | 0x234 | M | Needs // match-compiler: GC/3.0a5.2 (psq_lx epilogue); file swingstep.cpp |
| 80158328 | `GetCentripetal__10SwingStateCFv` | SwingState::GetCentripetal | 0x8 | M |  |
| 80158330 | `GetTangentialMagnitude__10SwingStateFv` | SwingState::GetTangentialMagnitude | 0x40 | M |  |
| 80158370 | `GetTangential__10SwingStateFv` | SwingState::GetTangential | 0x68 | M |  |
| 801583D8 | `GetAccelMagnitude__10SwingStateFv` | SwingState::GetAccelMagnitude | 0x8 | M |  |
| 801583E0 | `EnterIfSteady__10SwingStateFiPC11SwingParamsP13History<f,16>` | SwingState::EnterIfSteady | 0x4c | M |  |
| 8015842C | `IsSteady__13History<f,16>Ff` | History<f,16>::IsSteady | 0x74 | M |  |
| 801584A0 | `RangeWithin__13History<f,16>FPCfPCff` | History<f,16>::RangeWithin | 0x38 | M |  |
| 801584D8 | `GetMinMax__13History<f,16>FPfPf` | History<f,16>::GetMinMax | 0xbc | 97.7% | Every compiler adds one loop-alignment nop the original lacks |
| 80158594 | `Count__13History<f,16>Fv` | History<f,16>::Count | 0x20 | 98.5% | Only load order differs; 6 variants tried |
| 801585B4 | `IsReady__13History<f,16>Fv` | History<f,16>::IsReady | 0x60 | M |  |
| 80158614 | `GetFill__13History<f,16>Fv` | History<f,16>::GetFill | 0x44 | M |  |
| 80158658 | `EnterIfUnsteady__10SwingStateFiPC11SwingParamsP13History<f,16>` | SwingState::EnterIfUnsteady | 0x4c | M |  |
| 801586A4 | `Analyse__10SwingStateFPC11SwingParamsP13History<f,16>` | SwingState::Analyse | 0xe4 | M |  |
| 80158788 | `__ct__14ThrowProcessorFv` | ThrowProcessor::ThrowProcessor | 0x60 | M |  |
| 801587E8 | `__dt__13History<f,16>Fv` | History<f,16>::~History | 0x40 | M |  |
| 80158828 | `__ct__13History<f,16>FRCfRCfff` | History<f,16>::History | 0x2c | M |  |
| 80158854 | `__dt__14ThrowProcessorFv` | ThrowProcessor::~ThrowProcessor | 0x5c | M |  |
| 801588B0 | `Feed__14ThrowProcessorFRQ25eastl39vector<11ThrowSample,Q24PQRS9Allocator>PC11SwingParams` | ThrowProcessor::Feed | 0xa0 | M |  |
| 80158950 | `size__Q25eastl39vector<11ThrowSample,Q24PQRS9Allocator>CFv` | eastl::vector<11ThrowSample,Q24PQRS9Allocator>::size | 0x28 | M |  |
| 80158978 | `__vc__Q25eastl39vector<11ThrowSample,Q24PQRS9Allocator>FUl` | eastl::vector<11ThrowSample,Q24PQRS9Allocator>::__vc | 0x10 | M |  |
| 80158988 | `__as__10SwingStateFRC10SwingState` | SwingState::__as | 0x70 | M |  |
| 801589F8 | `Finish__14ThrowProcessorFPC11SwingParams` | ThrowProcessor::Finish | 0x58 | M |  |
| 80158A50 | `Push__13History<f,16>FRCf` | History<f,16>::Push | 0x60 | M |  |
| 80158AB0 | `Next__13History<f,16>Fi` | History<f,16>::Next | 0x1c | M |  |
| 80158ACC | `IsValidThrow__14ThrowProcessorFPC11SwingParams` | ThrowProcessor::IsValidThrow | 0x48 | M |  |
| 80158B14 | `Reset__14ThrowProcessorFb` | ThrowProcessor::Reset | 0x7c | M |  |
| 80158B90 | `Clear__13History<f,16>Fv` | History<f,16>::Clear | 0x10 | M |  |
| 80158CDC | `size__Q25eastl34vector<7Vector4,Q24PQRS9Allocator>CFv` | eastl::vector<7Vector4,Q24PQRS9Allocator>::size | 0x18 | M |  |
| 80158D60 | `__ct__11ThrowSampleFRC11ThrowSample` | ThrowSample::ThrowSample | 0x50 | M |  |
| 80158DB0 | `__vc__Q25eastl34vector<7Vector4,Q24PQRS9Allocator>FUl` | eastl::vector<7Vector4,Q24PQRS9Allocator>::__vc | 0x10 | M |  |
| 80158DC0 | `__ct__11ThrowSampleFv` | ThrowSample::ThrowSample | 0x6c | M |  |
| 80158E2C | `__ct__19ThrowProjectileToolFP8InputHubiP9ToolOwnerP8ToolData` | ThrowProjectileTool::ThrowProjectileTool | 0xb4 | ctx | Addresses alloc-tag strings |
| 80158EE0 | `__dt__20ThrowStrengthTrackerFv` | ThrowStrengthTracker::~ThrowStrengthTracker | 0x5c | M |  |
| 80158F3C | `__dt__12History<f,6>Fv` | History<f,6>::~History | 0x40 | M |  |
| 80158F7C | `__ct__20ThrowStrengthTrackerFf` | ThrowStrengthTracker::ThrowStrengthTracker | 0x54 | M |  |
| 80158FD0 | `__ct__12History<f,6>FRCfRCfff` | History<f,6>::History | 0x2c | M |  |
| 80158FFC | `__dt__19ThrowProjectileToolFv` | ThrowProjectileTool::~ThrowProjectileTool | 0x94 | M |  |
| 80159090 | `FeedSamples__19ThrowProjectileToolFv` | ThrowProjectileTool::FeedSamples | 0xb0 | M |  |
| 80159140 | `__dt__Q25eastl39vector<11ThrowSample,Q24PQRS9Allocator>Fv` | eastl::vector<11ThrowSample,Q24PQRS9Allocator>::~vector | 0x68 | M |  |
| 801591A8 | `__dt__Q25eastl43VectorBase<11ThrowSample,Q24PQRS9Allocator>Fv` | eastl::VectorBase<11ThrowSample,Q24PQRS9Allocator>::~VectorBase | 0x88 | M |  |
| 80159230 | `DoDestroyValues__Q25eastl39vector<11ThrowSample,Q24PQRS9Allocator>FP11ThrowSampleP11ThrowSample` | eastl::vector<11ThrowSample,Q24PQRS9Allocator>::DoDestroyValues | 0x4 | M |  |
| 80159234 | `GetSwing__11ThrowParamsCFv` | ThrowParams::GetSwing | 0x4 | M |  |
| 80159238 | `GetThrowParams__19ThrowProjectileToolFv` | ThrowProjectileTool::GetThrowParams | 0x10 | 48.8% | dtk merges it with the tail-called 0x80159240; real fn is 8 bytes and is exact |
| 80159248 | `__ct__Q25eastl39vector<11ThrowSample,Q24PQRS9Allocator>Fv` | eastl::vector<11ThrowSample,Q24PQRS9Allocator>::vector | 0x30 | M |  |
| 80159278 | `__ct__Q25eastl43VectorBase<11ThrowSample,Q24PQRS9Allocator>Fv` | eastl::VectorBase<11ThrowSample,Q24PQRS9Allocator>::VectorBase | 0x4c | ctx | "EASTL vector" name string |
| 801592C4 | `Update__19ThrowProjectileToolFv` | ThrowProjectileTool::Update | 0x58 | M |  |
| 8015931C | `PostUpdate__19ThrowProjectileToolFv` | ThrowProjectileTool::PostUpdate | 0x54 | M |  |
| 80159370 | `OnActivatePressed__19ThrowProjectileToolFf` | ThrowProjectileTool::OnActivatePressed | 0x260 | ctx | Strings ("throw_failed" etc.) |
| 801595D0 | `Reset__20ThrowStrengthTrackerFv` | ThrowStrengthTracker::Reset | 0x4c | M |  |
| 8015961C | `Clear__12History<f,6>Fv` | History<f,6>::Clear | 0x10 | M |  |
| 8015962C | `vfB0__19ThrowProjectileToolFv` | ThrowProjectileTool::vfB0 | 0x70 | M |  |
| 8015969C | `OnActivateHeld__19ThrowProjectileToolFf` | ThrowProjectileTool::OnActivateHeld | 0xcc | M |  |
| 80159768 | `GetPhase__10SwingStateFv` | SwingState::GetPhase | 0x8 | M |  |
| 80159770 | `GetResult__14ThrowProcessorFv` | ThrowProcessor::GetResult | 0x4 | M |  |
| 80159774 | `GetPreviousState__14ThrowProcessorFv` | ThrowProcessor::GetPreviousState | 0x8 | M |  |
| 8015977C | `GetThrowSpeed__19ThrowProjectileToolFv` | ThrowProjectileTool::GetThrowSpeed | 0x60 | M |  |
| 801597DC | `GetFire__11ThrowParamsCFv` | ThrowParams::GetFire | 0x8 | M |  |
| 801597E4 | `GetGrade__19ThrowProjectileToolFv` | ThrowProjectileTool::GetGrade | 0x90 | M |  |
| 80159874 | `OnFired__19ThrowProjectileToolFP4Shot` | ThrowProjectileTool::OnFired | 0xa4 | M |  |
| 80159918 | `GetKind__4ShotFv` | Shot::GetKind | 0x8 | M |  |
| 80159920 | `OnActivateReleased__19ThrowProjectileToolFbf` | ThrowProjectileTool::OnActivateReleased | 0x2a0 | M |  |
| 80159BC0 | `GetRumble__11ThrowParamsCFv` | ThrowParams::GetRumble | 0x8 | M |  |
| 80159EC8 | `UpdateEffect__19ThrowProjectileToolFv` | ThrowProjectileTool::UpdateEffect | 0xec | M |  |
| 80159FB4 | `GetSmoothed__20ThrowStrengthTrackerFv` | ThrowStrengthTracker::GetSmoothed | 0x8 | M |  |
| 80159FBC | `Average__12History<f,6>Fv` | History<f,6>::Average | 0xb4 | M |  |
| 8015A070 | `Next__12History<f,6>Fi` | History<f,6>::Next | 0x1c | M |  |
| 8015A420 | `Reset__19ThrowProjectileToolFv` | ThrowProjectileTool::Reset | 0x3c | M |  |
| 8015A50C | `ClearPending__19ThrowProjectileToolFUi` | ThrowProjectileTool::ClearPending | 0x18 | M |  |
| 8015A524 | `Update__20ThrowStrengthTrackerFffffb` | ThrowStrengthTracker::Update | 0xf0 | M |  |
| 8015A614 | `Push__12History<f,6>FRCf` | History<f,6>::Push | 0x60 | M |  |
| 8015A674 | `Set__20ThrowStrengthTrackerFffff` | ThrowStrengthTracker::Set | 0x34 | M |  |
| 8015A6A8 | `GetPercent__20ThrowStrengthTrackerFv` | ThrowStrengthTracker::GetPercent | 0x2c | M |  |
| 8015A6D4 | `Record__20ThrowStrengthTrackerFP14ThrowProcessor` | ThrowStrengthTracker::Record | 0x4 | M |  |
| 8015A6D8 | `SetLob__19ThrowProjectileToolFv` | ThrowProjectileTool::SetLob | 0x4 | M |  |
| 8015A6DC | `GetMode__19ThrowProjectileToolFv` | ThrowProjectileTool::GetMode | 0x1c | M |  |
| 8015A6F8 | `IsIdle__19ThrowProjectileToolFv` | ThrowProjectileTool::IsIdle | 0x1c | M |  |
| 8015A714 | `IsIdle__14ProjectileToolFv` | ProjectileTool::IsIdle | 0x2c | M |  |
| 8015A740 | `vfA8__19ThrowProjectileToolFv` | ThrowProjectileTool::vfA8 | 0x4 | M |  |
| 8015A744 | `RefuseUse__19ThrowProjectileToolFb` | ThrowProjectileTool::RefuseUse | 0x124 | 49.1% | Original copies a char array bytewise; CW emits word copies for every variant tried |
| 8015A868 | `SetFlags__19ThrowProjectileToolFUi` | ThrowProjectileTool::SetFlags | 0x3c | M |  |
| 8015A8A4 | `ClearFlags__19ThrowProjectileToolFUi` | ThrowProjectileTool::ClearFlags | 0xa0 | M |  |
| 8015A944 | `CanUse__19ThrowProjectileToolFPv` | ThrowProjectileTool::CanUse | 0x1c | M |  |
| 8015A960 | `UpdateBusy__19ThrowProjectileToolFv` | ThrowProjectileTool::UpdateBusy | 0x20 | M |  |
| 8015AD38 | `ThunkA0__4ToolFv` | Tool::ThunkA0 | 0x10 | M |  |
| 8015AD48 | `Thunk9C__4ToolFv` | Tool::Thunk9C | 0x10 | M |  |
| 8015AE80 | `Thunk98__4ToolFv` | Tool::Thunk98 | 0x10 | M |  |
| 8015AE90 | `__dt__4ToolFv` | Tool::~Tool | 0xa4 | M |  |
| 8015B35C | `vf94__4ToolFv` | Tool::vf94 | 0x8 | M |  |
| 8015B364 | `IsEngaged__4ToolFv` | Tool::IsEngaged | 0x34 | M |  |
| 8015B80C | `Thunk58__4ToolFf` | Tool::Thunk58 | 0x10 | M |  |
| 8015B81C | `Thunk74__4ToolFv` | Tool::Thunk74 | 0x10 | M |  |
| 8015B82C | `vf74__4ToolFv` | Tool::vf74 | 0x4 | M |  |
| 8015B830 | `Thunk70__4ToolFv` | Tool::Thunk70 | 0x10 | M |  |
| 8015B840 | `vf70__4ToolFv` | Tool::vf70 | 0x4 | M |  |
| 8015B844 | `Thunk6C__4ToolFv` | Tool::Thunk6C | 0x10 | M |  |
| 8015B854 | `vf6C__4ToolFv` | Tool::vf6C | 0x4 | M |  |
| 8015B858 | `Thunk68__4ToolFv` | Tool::Thunk68 | 0x10 | M |  |
| 8015B868 | `vf68__4ToolFv` | Tool::vf68 | 0x4 | M |  |
| 8015B86C | `ReleaseThunk__4ToolFf` | Tool::ReleaseThunk | 0x14 | M |  |
| 8015B880 | `HeldThunk__4ToolFf` | Tool::HeldThunk | 0x10 | M |  |
| 8015B9B8 | `PressThunk__4ToolFf` | Tool::PressThunk | 0x10 | M |  |
| 8015B9C8 | `Cancel__4ToolFv` | Tool::Cancel | 0x18 | M |  |
| 8015B9E0 | `vf48__4ToolFv` | Tool::vf48 | 0x40 | M |  |
| 8015BA20 | `SetAim__4ToolFRC7Vector4` | Tool::SetAim | 0x8 | M |  |
| 8015BB84 | `IsIdle__4ToolFv` | Tool::IsIdle | 0x8 | M |  |
| 8015BB8C | `GetPointer__4ToolFv` | Tool::GetPointer | 0x2c | 81.8% | Original schedules lwz r3,0x44(r3) before stw r0; no variant reproduces it |
| 8015BBB8 | `OnActivateReleased__4ToolFbf` | Tool::OnActivateReleased | 0x28 | M |  |
| 8015BBE0 | `OnActivateHeld__4ToolFf` | Tool::OnActivateHeld | 0x20 | M |  |
| 8015C130 | `GetBlocker__4ToolFv` | Tool::GetBlocker | 0x24 | M |  |
| 8015C220 | `GetPlayer__4ToolFv` | Tool::GetPlayer | 0x38 | 85.7% | Same scheduling difference as GetPointer |

The demangled column drops parameter lists; the mangled name has them.

## Class layouts

### Tool (0x280 bytes, vtable 0x80584E68, ctor 0x8015AAAC) : InputListener

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x000 | vptr | InputListener/Tool vtable | ctor/dtor store it | [V] |
| 0x004 | InputHub* | m_hub | `OnActivateReleased` unregisters from it (mask 0x200D) | [V] |
| 0x010 | Vector4 | m_10 | dtor/ctor | [I] |
| 0x030 | ToolCursor | m_cursor | dtor calls ~ToolCursor 0x8002BDCC | [V] |
| 0x040 | int | m_index | ctor arg (ToolContext::m_index) | [I] |
| 0x044 | ToolOwner* | m_owner | GetOwner | [V] |
| 0x050 | Vector4 | m_aim | SetAim | [V] |
| 0x060 | ToolData* | m_toolData | GetSounds, GetThrowParams, GetProjectileData | [V] |
| 0x070 | InputBindings | m_bindings | dtor calls 0x800C6F24 | [V] |
| 0x1D0 | ToolTarget | m_targetInfo | size only | [I] |
| 0x250 | Vector4 | m_target | | [I] |
| 0x274 | bool | m_enabled | set on press, cleared on release | [V] |
| 0x275 | bool | m_busy | UpdateBusy | [V] |
| 0x278 | int | m_charges | uses left; 0 makes Pressed call RefuseUse; 0x7FFFFFFF = unlimited (0x8015C514 skips the decrement) | [V] |
| 0x27D | bool | m_recentlyFired | set by OnFired, cleared by a 0.3 s timer | [V] |

Vtable slots (+0x2C..+0xB0): Init, Shutdown, Update, PostUpdate, Render, Cancel, Reset,
vf48, OnActivatePressed(float dt) +0x4C, OnActivateHeld(float dt) +0x50,
OnActivateReleased(bool cancel, float) +0x54, vf58..vf74, GetMode +0x78, PickTarget +0x80,
UpdateBusy +0x88, CanUse +0x8C, IsEngaged +0x90, RefuseUse +0xA4, IsIdle +0xAC, vfB0.
Slot offsets are [V] (matched callers); names beyond Init/Update/Pressed/Held/Released are [I].

### ProjectileTool (0x2C0 bytes, vtable 0x80583DE8) : Tool

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x280 | Projectile*[4] | m_projectiles | SpawnProjectiles, Shutdown | [V] |
| 0x290 | Countdown (0x14) | m_cooldown | charge tick, ProjectileData::m_cooldown | [V] |
| 0x2A4 | bool | m_charging | BeginCharge sets, Released clears; drives rumble | [V] |
| 0x2A8 | ProjectileOwner* | m_launcher | built by Init (0x44 bytes); class name from the binary's tag "PQRS::Game::ProjectileTool::ProjectileOwner::HeapMem" | [V] |
| 0x2AC/0x2B0 | SoundVoice* | sound handles | Shutdown releases | [V] |
| 0x2B4 | float | m_2B4 | Tick countdown | [I] |

New virtuals: BeginCharge +0xB4, PlayFireSound +0xB8 [V offsets].

### ThrowProjectileTool (0x340 bytes, vtable 0x80583890) : ProjectileTool

| Off | Type | Name | How known | Tag |
|---|---|---|---|---|
| 0x2B8 | ThrowStrengthTracker (0x40) | m_tracker | ctor/dtor, Update | [V] |
| 0x2F8 | bool | m_locked | target locked on press | [V] |
| 0x2FC | int | m_grade | last grade 0..3, -1 initially (GetLastGrade) | [V] |
| 0x300 | u32 | m_flags | SetFlags/ClearFlags/GetMode | [V] |
| 0x304 | ThrowProcessor* | m_processor | new'd in ctor (0x100 bytes) | [V] |
| 0x308 | int | m_effect | effect index for Render; 4 = none pending | [V] |
| 0x30C | Effect* | m_30C | spawned effect | [I] |
| 0x310 | Countdown | m_firedTimer | 0.3 s after a throw | [V] |
| 0x330 | Vector4 | m_fireAim | aim at fire time | [I] |

### Throw detection

- `ThrowSample` (0x30): accel Vector4 @0, int @0x10, Vector4 @0x20 [V].
- `SwingState` (0x50): m_state @0 (2 = tracking), m_accel @0x10, m_accum @0x20,
  Vector4 @0x30, flag @0x40, m_phase @0x44 (1 swinging, 2 fall-off) [V offsets].
- `ThrowProcessor` (0x100): m_current @0, m_previous @0x50, History<float,16> @0xA0,
  bool @0xF8 [V].
- `History<T,N>`: vptr @0, m_initial @4, m_values[N+1], m_head, m_tail, m_alpha, m_beta;
  ring buffer with exponential averaging [V].
- `ThrowStrengthTracker` (0x40): ratio @0, peak @4, clamped @8, divisor @0xC,
  History<float,6> @0x10 [V].
- `ThrowParams` (0x40): SwingParams 0x00-0x1C, FireParams 0x20-0x34, RumbleParams
  0x38/0x3C; field names are the data keys from docs/throw-mod-design.md [V offsets].
- `ToolData`: m_className char[0x18] @0x1C, ToolSounds @0x34, ProjectileData* @0x138,
  ThrowParams* @0x13C [V].
- `ConstraintTool` (0x330): see tools.h; offsets [V] from ctor/dtor, meanings unknown.

## For mods

- **Throw pipeline.** `ThrowProjectileTool::FeedSamples` (0x80159090) builds a
  ThrowSampleList and calls `ThrowProcessor::Feed` (0x801588B0), which runs
  `SwingState::Step` (0x801580F4) per sample, then `Finish` (History push + `Analyse`).
  `IsValidThrow` (0x80158ACC) gates the release. Hooking Feed or Step sees every sample;
  replacing IsValidThrow changes what counts as a throw.
- **Strength and grade.** `ThrowStrengthTracker::Update/Set` (0x8015A524/0x8015A674)
  clamp the raw strength; `GetPercent` is what the HUD meter uses [I]. `GetThrowSpeed`
  (0x8015977C) = max(percent, FireParams+0x8) * FireParams+0x4 [V, 0x8015977C].
  `GetGrade` (0x801597E4) compares against the FireParams thresholds; the grade is the
  projectile slot passed to FireFree/FireAtTarget, so grade 3 presumably fires slot 3 [I: FireFree is not decompiled].
  Weak throws call `Level::OnWeakThrow`.
- **Release.** `ThrowProjectileTool::OnActivateReleased` fires, rumbles
  (RumbleParams), sets m_grade, starts m_firedTimer. `OnFired` (0x80159874) gets the Shot.
- **Ammo.** m_charges (+0x278) is uses left; when 0, Pressed calls RefuseUse
  (plays "throw_failed_16k"). Writing it gives or takes throws.
- **Flags (+0x300).** bit0 = limited/locked mode: GetMode returns 4, CanUse true,
  IsIdle false. SetFlags(3) when the level limits throws and charges > 0. bit2 is set
  temporarily inside ClearFlags.
- **Creating tools.** `ToolData::CreateTool` (0x80126878) compares m_className, in order, with
  ThrowProjectileTool, ThrowProjectileLobTool (same class, then SetLob), HoseTool,
  ProjectileTool, ConstraintTool, BeamTool, BuildTool, HammerTool, ColorWheelTool; news the class with
  (hub, context->m_index, owner, this), then calls vtable +0x2C (Init). A mod can add a
  tool type by hooking CreateTool and returning its own Tool subclass that fills the
  same vtable slots.
- **Input.** Tools are InputListeners; the Press/Held/Release thunks (0x8015B9B8,
  0x8015B880, 0x8015B86C) forward to vtable +0x4C/+0x50/+0x54 with the float in f1.

## Compiler and tooling findings

- **Compiler mismatch evidence.** Aligned-frame epilogues that restore FPRs use
  `li r0,-8; psq_lx` in the original. Only the GC/3.0a* compilers emit that; every Wii
  build in the package emits `psq_l -8(r10)`. `SwingState::Step` matches only with
  GC/3.0a5.2, but GC builds break many other functions. The real compiler is probably an
  intermediate build that is not in the package [I]. FireFree (0x801568B8) and other
  float-heavy aligned-frame functions will hit the same wall.
- **Scheduling.** GetPointer/GetPlayer: the original issues `lwz r3,0x44(r3)` before
  `stw r0,..(r1)`; no compiler or source shape reproduced it.
- **dtk tail-call merging.** dtk joins a function with an adjacent one it tail-calls
  (0x80159238+0x80159240, 0x8014E190+0x8014E198). Naming the inner one makes
  `--check-names` report "not a function start", so those lines are commented out in
  tools.txt. Fix belongs in the dtk config (split the symbols).
- **Bulk-TU strings.** CreateTool's string offsets differ by 4 because the first
  literal is 8-aligned in the original pool; not fixable from one function.
- **Recipes that worked:** declare a virtual before data to put the vptr at 0 (History);
  first-declared local gets r31 (FeedSamples); split a product into a temp to stop
  fmadds fusion (rumble); an enum-typed local prevents an mfcr bool return (GetGrade);
  mark Vector4 `aligned(16)` to get stwux aligned frames; give >8-byte globals a real
  size so they are addressed with lis/addi, not @sda21.

## Open questions

- `Vector4` empty ctor 0x80008E98 vs the blocks system's `Vec4`/`VecB` ctor
  0x80009BB4: two identical empty ctors in different TUs; which class is which is [I].
- ToolOwner and the functions named FindPlayer/GetTeam/GetTeamColor (0x800B3710 etc.):
  GetLockPosition suggests 0x800B3710 is really "GetViewOf(owner)" returning a camera
  view; names are provisional.
- Not attempted: Tool::Tool (0x8015AAAC, builds PTMF delegates), ThrowProjectileTool::
  Render (0x8015A100), GetLockPosition (0x8015A45C), FireFree, FireAtTarget,
  BuildThrowSamples (0x80158BA0), and BeamTool/BuildTool/HammerTool/HoseTool behaviour.
- Meanings of the unnamed vtable slots (vf48, vf58..vf74, vf84, vf94..vfA0, vfA8, vfB0).
