#!/usr/bin/env pwsh
# Builds a ready-to-play Windows package from a finished setup: the runtime,
# the recompiled game module, the mods and the controller config, plus a
# launcher that extracts the player's own disc on first run.
# No game assets and no disc image go in the package.
#
#   tools\package.ps1 [version]   # writes build\release\<name>.zip
#
# Run tools\setup.ps1 first.

$ErrorActionPreference = 'Stop'

$Root     = Split-Path $PSScriptRoot -Parent
$Template = "$Root\third_party\ModernGekko-Template"
$MgBuild  = "$Template\lib\ModernGekko\build"
$Version  = if ($args[0]) { $args[0] } else {
    git -C $Root describe --tags --always --dirty 2>$null
}
$Name     = "boomblox-recomp-$Version-windows-x86_64"
$Out      = "$Root\build\release"
$Pkg      = "$Out\$Name\boomblox"

function Fail([string]$msg) {
    Write-Host "error: $msg" -ForegroundColor Red; exit 1
}

# --- Preflight ---------------------------------------------------------------
$Runner = "$MgBuild\moderngekko-run.exe"
if (-not (Test-Path $Runner)) { Fail "runtime not built; run tools\setup.ps1 first" }

$Modules = @(Get-ChildItem "$Template\build\modules\RBKE69\*\gRBKE69_recomp.dll" -ErrorAction SilentlyContinue)
if ($Modules.Count -eq 0) { Fail "game module not built; run tools\setup.ps1 first" }
if ($Modules.Count -gt 1) { Fail "more than one game module in build/modules; remove stale ones" }

$Nodtool = "$Root\third_party\bin\nodtool.exe"
if (-not (Test-Path $Nodtool)) { Fail "nodtool not found; run tools\setup.ps1 first" }

# --- Build mods --------------------------------------------------------------
& "$Root\tools\build-mods.ps1"
if ($LASTEXITCODE -ne 0) { Fail "build-mods.ps1 failed" }

# --- Layout ------------------------------------------------------------------
Remove-Item -Recurse -Force "$Out\$Name" -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force `
    "$Pkg\runtime\Sys",
    "$Pkg\game-module",
    "$Pkg\user\Config",
    "$Pkg\user\Mods",
    "$Pkg\licenses" | Out-Null

# Runtime
Copy-Item $Runner "$Pkg\runtime\"
# Dolphin looks for Sys/ beside the executable on Windows
Copy-Item "$MgBuild\Sys" "$Pkg\runtime\Sys" -Recurse
Copy-Item $Nodtool "$Pkg\runtime\"

# Bundle any non-system DLLs that sit beside moderngekko-run.exe
# (SDL2, etc. that ModernGekko may have placed there during the build)
$SystemDlls = @(
    'kernel32', 'user32', 'gdi32', 'winspool', 'comdlg32', 'advapi32',
    'shell32', 'ole32', 'oleaut32', 'uuid', 'odbc32', 'odbccp32',
    'ntdll', 'ws2_32', 'mswsock', 'rpcrt4', 'bcrypt', 'crypt32',
    'setupapi', 'cfgmgr32', 'winmm', 'imm32', 'version', 'dwmapi',
    'uxtheme', 'd3d11', 'd3d12', 'dxgi', 'vulkan-1', 'opengl32',
    'vcruntime140', 'vcruntime140_1', 'msvcp140', 'concrt140',
    'api-ms-win-crt-runtime-l1-1-0', 'ucrtbase'
)
foreach ($dll in Get-ChildItem "$MgBuild\*.dll" -ErrorAction SilentlyContinue) {
    $base = [System.IO.Path]::GetFileNameWithoutExtension($dll.Name).ToLower()
    if ($SystemDlls -notcontains $base) {
        Copy-Item $dll.FullName "$Pkg\runtime\"
    }
}

# Game module: the recompiled code (no assets)
Copy-Item $Modules[0].FullName "$Pkg\game-module\"
# Hash of main.dol so the launcher can verify the player's disc
$hash = (Get-FileHash "$Root\orig\extracted\sys\main.dol" -Algorithm SHA256).Hash.ToLower()
Set-Content "$Pkg\game-module\main.dol.sha256" $hash -Encoding ascii

# Mods and controller profile
$mgmFiles = Get-ChildItem "$Root\runtime\user\Mods\*.mgm" -ErrorAction SilentlyContinue
if ($mgmFiles) { Copy-Item $mgmFiles.FullName "$Pkg\user\Mods\" }
Copy-Item "$Root\runtime\user\Config\WiimoteNew.ini" "$Pkg\user\Config\"

# Launcher
Copy-Item "$Root\tools\package\boomblox.ps1" "$Pkg\boomblox.ps1"
Copy-Item "$Root\tools\package\boomblox.bat" "$Pkg\boomblox.bat"
Copy-Item "$Root\tools\package\README-windows.txt" "$Pkg\README.txt"

# Licenses
Copy-Item "$Root\LICENSE" "$Pkg\licenses\GPL-3.0.txt"
$nodtoolVersion = (& $Nodtool --version 2>$null) -replace '^nodtool ', ''
@"
boomblox-recomp $Version ($(git -C $Root rev-parse HEAD))
Source: https://github.com/claytomode/boomblox-recomp

Built from these upstream commits, with the patches in the repository's patches/ folder:
  ModernGekko-Template $(git -C $Template rev-parse HEAD)
$(git -C $Template submodule status --recursive |
    Where-Object { $_ -notmatch 'Externals' } |
    ForEach-Object { "  " + ($_ -replace '^[\s\+\-]', '').Trim() })

moderngekko-run.exe, game-module: GPL-3.0-or-later (ModernGekko, Dolphin, DolRecomp).
  Sources: https://github.com/ExpansionPak/ModernGekko-Template and its submodules.
nodtool: MIT or Apache-2.0, $nodtoolVersion, https://github.com/encounter/nod
Mods (user/Mods): GPL-3.0, source in the repository's mods/ folder.
"@ | Set-Content "$Pkg\licenses\SOURCES.txt" -Encoding utf8

# --- Safety check: no disc data in the package ------------------------------
$gameData = Get-ChildItem $Pkg -Recurse -Include *.dol,*.rpk,*.rvz,*.iso,*.wbfs,*.loc
if ($gameData) { Fail "game data found in the package: $($gameData.FullName -join ', ')" }

# --- Zip ---------------------------------------------------------------------
$ZipPath = "$Out\$Name.zip"
Remove-Item $ZipPath -ErrorAction SilentlyContinue
Compress-Archive -Path "$Out\$Name\*" -DestinationPath $ZipPath
$size = "{0:N1} MB" -f ((Get-Item $ZipPath).Length / 1MB)
Write-Host "Wrote $ZipPath ($size)"
