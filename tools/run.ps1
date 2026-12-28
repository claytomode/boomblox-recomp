#!/usr/bin/env pwsh
# Recompiles main.dol (cached by DOL hash) and launches the game.
#
#   tools\run.ps1                         # portable C backend
#   $env:BACKEND='llvm'; tools\run.ps1    # optimized LLVM backend
#   tools\run.ps1 --headless              # extra args go to moderngekko-run
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\windows-env.ps1"

$Root     = Split-Path $PSScriptRoot -Parent
$Template = "$Root\third_party\ModernGekko-Template"

# moderngekko-port rebuilds the module if anything changed, which needs the
# compilers on PATH.
Enter-VsEnv

# Windows has native Vulkan; no MoltenVK needed.
$graphics = if ($env:GRAPHICS) { $env:GRAPHICS } else { 'Vulkan' }
$backend  = if ($env:BACKEND)  { $env:BACKEND  } else { 'c' }

& "$Root\tools\build-mods.ps1"

$env:BOOMBLOX_GAME_DIR = "$Root\orig\extracted"
$Port = "$Template\lib\ModernGekko\build\moderngekko-port.exe"

# Run guest code on Dolphin's JIT, with mod hooks compiled into its blocks:
# on Windows the statically recompiled code runs at about half speed
# (see patches/README.md). STATICRECOMP_JIT=0 runs the recompiled code.
if (-not $env:STATICRECOMP_JIT) { $env:STATICRECOMP_JIT = '1' }

$env:CFLAGS = $ModuleCFlags
Push-Location $Template
try {
    & $Port run extracted/BoomBlox `
        --backend $backend --toolchain clang --opt-level $ModuleOptLevel --output $ModulesDir -- `
        --user-dir "$Root\runtime\user" --graphics $graphics @args
} finally {
    Pop-Location
}
