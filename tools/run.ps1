#!/usr/bin/env pwsh
# Recompiles main.dol (cached by DOL hash) and launches the game.
#
#   tools\run.ps1               # portable C backend
#   $env:BACKEND='llvm'; tools\run.ps1   # optimized LLVM backend
#   tools\run.ps1 --headless    # extra args go to moderngekko-port
$ErrorActionPreference = 'Stop'

$Root     = Split-Path $PSScriptRoot -Parent
$Template = "$Root\third_party\ModernGekko-Template"

# Import the VS build environment so moderngekko-port can JIT-compile the
# recompiled C module at run time.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath 2>$null
    if ($vsPath) {
        $vcvars = "$vsPath\VC\Auxiliary\Build\vcvars64.bat"
        $envLines = cmd /c "`"$vcvars`" >nul 2>&1 && set" 2>$null
        foreach ($line in $envLines) {
            if ($line -match '^([^=]+)=(.*)$') {
                [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
            }
        }
    }
}

# Windows has native Vulkan; no MoltenVK needed.
$graphics = if ($env:GRAPHICS) { $env:GRAPHICS } else { 'Vulkan' }
$backend  = if ($env:BACKEND)  { $env:BACKEND  } else { 'c' }

& "$Root\tools\build-mods.ps1"

$env:BOOMBLOX_GAME_DIR = "$Root\orig\extracted"
$Port = "$Template\lib\ModernGekko\build\moderngekko-port.exe"

Push-Location $Template
try {
    & $Port run extracted/BoomBlox `
        --backend $backend --toolchain auto --output build/modules -- `
        --user-dir "$Root\runtime\user" --graphics $graphics @args
} finally {
    Pop-Location
}
