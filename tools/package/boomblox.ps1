#!/usr/bin/env pwsh
# Boom Blox recomp launcher for Windows.
#
#   .\boomblox.bat path\to\your-disc.rvz   # first run: extracts disc, then plays
#   .\boomblox.bat                         # after that
#
# Or run boomblox.ps1 directly in PowerShell.
# Extra options go to the runner, e.g. .\boomblox.bat --fullscreen
# Set $env:GRAPHICS=OGL to use OpenGL instead of Vulkan.
$ErrorActionPreference = 'Stop'

$Dir    = Split-Path $MyInvocation.MyCommand.Path -Parent
# BOOMBLOX_GAME points at an already extracted disc (used by the package test)
$Game   = if ($env:BOOMBLOX_GAME) { $env:BOOMBLOX_GAME } else { "$Dir\game" }
$GameId = "RBKE69"

function Fail([string]$msg) {
    Write-Host "error: $msg" -ForegroundColor Red; exit 1
}

# Clear the Mark of the Web (download quarantine) so Windows lets the
# programs run without SmartScreen warnings. Only needed once after download.
$exes = Get-ChildItem "$Dir\runtime\*.exe" -ErrorAction SilentlyContinue
foreach ($exe in $exes) {
    try { Unblock-File $exe.FullName -ErrorAction SilentlyContinue } catch {}
}

# First run: extract the player's own disc.
if (-not (Test-Path "$Game\sys\main.dol")) {
    $disc = $args[0]
    if (-not $disc -or -not (Test-Path $disc)) {
        Write-Host "First run: give the path to your own Boom Blox disc dump (USA, .rvz/.iso/.wbfs):"
        Write-Host "  .\boomblox.bat path\to\your-disc.rvz"
        if ($disc) { Fail "file not found: $disc" }
        exit 1
    }
    $infoOut = & "$Dir\runtime\nodtool.exe" info $disc
    $id = ($infoOut | Select-String '^Game ID:') -replace '^.*Game ID:\s*', ''
    if (-not $id) { Fail "could not read a Wii disc from: $disc" }
    if ($id.Trim() -ne $GameId) {
        Fail "this disc is $($id.Trim()); this build needs the USA release of Boom Blox ($GameId)."
    }
    Write-Host "Extracting your disc, this takes about a minute."
    Remove-Item -Recurse -Force "$Game.tmp" -ErrorAction SilentlyContinue
    & "$Dir\runtime\nodtool.exe" extract -q $disc "$Game.tmp"
    Move-Item "$Game.tmp" $Game
    $extraArgs = if ($args.Count -gt 1) { $args[1..($args.Count-1)] } else { @() }
} elseif ($args.Count -gt 0 -and (Test-Path $args[0])) {
    # Already extracted; ignore a disc path if passed again
    $extraArgs = if ($args.Count -gt 1) { $args[1..($args.Count-1)] } else { @() }
} else {
    $extraArgs = $args
}

# Verify the disc matches the build.
$want = (Get-Content "$Dir\game-module\main.dol.sha256" -Raw).Trim()
$have = (Get-FileHash "$Game\sys\main.dol" -Algorithm SHA256).Hash.ToLower()
if ($want -ne $have) {
    Fail "your disc's game code differs from the one this build was made for (USA, revision 0)."
}

$module = (Get-ChildItem "$Dir\game-module\*.dll" | Select-Object -First 1).FullName
$env:BOOMBLOX_GAME_DIR = $Game
$graphics = if ($env:GRAPHICS) { $env:GRAPHICS } else { 'Vulkan' }
# Dolphin's JIT runs the game, with the mods hooked into it (full speed on
# Windows). Set STATICRECOMP_JIT=0 to run the recompiled code instead.
if (-not $env:STATICRECOMP_JIT) { $env:STATICRECOMP_JIT = '1' }

& "$Dir\runtime\moderngekko-run.exe" `
    --game $Game --module $module `
    --user-dir "$Dir\user" --graphics $graphics @extraArgs
