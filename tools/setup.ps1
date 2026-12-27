#!/usr/bin/env pwsh
# One-time setup for Windows: checks prerequisites, extracts your disc dump,
# builds the recompilation toolchain, and compiles the game.
# Safe to re-run; finished steps are skipped.
#
#   tools\setup.ps1 path\to\your-disc.{rvz,iso,wbfs}
#
# Needs: Visual Studio 2022 (or Build Tools) with the
#   "Desktop development with C++" workload, plus CMake and Ninja on PATH.
#
# Install missing tools (run PowerShell as Administrator once):
#   winget install Kitware.CMake Ninja-build.Ninja
#   winget install Microsoft.VisualStudio.2022.BuildTools
#   (then open VS Installer and add the "Desktop development with C++" workload)

$ErrorActionPreference = 'Stop'

$Root     = Split-Path $PSScriptRoot -Parent
$Disc     = $args[0]
$Template = "$Root\third_party\ModernGekko-Template"
$Bin      = "$Root\third_party\bin"
$Logs     = "$Root\build\logs"
$GameId   = "RBKE69"
$NodtoolVersion = "v1.4.4"
$NodtoolSha256  = "fb3203a68a59fa19ba9de0aa2f8c339396b6e4c5f9274d0858d302074cdedf8b"
$Steps    = 6

$StartTime = [datetime]::Now

function Step([int]$n, [string]$msg) {
    Write-Host ""
    Write-Host "[$n/$Steps] $msg" -ForegroundColor Cyan
}
function Fail([string]$msg) {
    Write-Host ""
    Write-Host "error: $msg" -ForegroundColor Red
    exit 1
}
function Run {
    & $args
    if ($LASTEXITCODE -ne 0) { Fail "Command failed: $($args[0])" }
}
function Elapsed {
    $e = ([datetime]::Now - $StartTime).TotalSeconds
    "{0}m{1:D2}s" -f [int]($e / 60), ([int]$e % 60)
}

New-Item -ItemType Directory -Force $Logs, $Bin | Out-Null

# --- 1. Prerequisites --------------------------------------------------------
Step 1 "Checking prerequisites"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Fail @"
Visual Studio 2022 not found. Install VS2022 Build Tools:
  winget install Microsoft.VisualStudio.2022.BuildTools
Then open the VS Installer and add the 'Desktop development with C++' workload.
"@
}
$script:VsPath = & $vswhere -latest `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath 2>$null
if (-not $script:VsPath) {
    Fail @"
The C++ workload is missing from Visual Studio.
Open the VS Installer, select Modify, and add 'Desktop development with C++'.
"@
}
Write-Host "Visual Studio: $script:VsPath"

foreach ($tool in @('cmake', 'ninja', 'git')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        $hint = @{ cmake = 'winget install Kitware.CMake'
                   ninja = 'winget install Ninja-build.Ninja'
                   git   = 'winget install Git.Git' }[$tool]
        Fail "$tool not found in PATH. Install with: $hint"
    }
    Write-Host "${tool}: $((Get-Command $tool).Source)"
}
Write-Host "OK"

# --- Import VS build environment --------------------------------------------
# Sources vcvars64.bat into the current process so cmake/ninja find cl.exe.
Write-Host "Loading VS build environment..."
$Vcvars = "$script:VsPath\VC\Auxiliary\Build\vcvars64.bat"
$envLines = cmd /c "`"$Vcvars`" >nul 2>&1 && set"
foreach ($line in $envLines) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}
Write-Host "OK"

# --- 2. nodtool --------------------------------------------------------------
Step 2 "Getting nodtool"
$Nodtool = "$Bin\nodtool.exe"
if (-not (Test-Path $Nodtool)) {
    $url = "https://github.com/encounter/nod/releases/download/$NodtoolVersion/nodtool-windows-x86_64.exe"
    Write-Host "Downloading nodtool $NodtoolVersion..."
    Invoke-WebRequest -Uri $url -OutFile "$Nodtool.tmp" -UseBasicParsing
    $hash = (Get-FileHash "$Nodtool.tmp" -Algorithm SHA256).Hash.ToLower()
    if ($hash -ne $NodtoolSha256) {
        Remove-Item "$Nodtool.tmp"
        Fail "nodtool checksum mismatch (got $hash, expected $NodtoolSha256)"
    }
    Move-Item "$Nodtool.tmp" $Nodtool
    Write-Host "Downloaded OK"
} else {
    Write-Host "Already present, skipping download."
}
Write-Host "OK"

# --- 3. Disc -----------------------------------------------------------------
Step 3 "Extracting your disc"
if (Test-Path "$Root\orig\extracted\sys\main.dol") {
    Write-Host "Already extracted, skipping."
} else {
    if (-not $Disc) {
        Fail "No disc given. Usage: tools\setup.ps1 path\to\your-disc.{rvz,iso,wbfs}"
    }
    if (-not (Test-Path $Disc)) { Fail "Disc file not found: $Disc" }

    $infoOut = & $Nodtool info $Disc
    $id = ($infoOut | Select-String '^Game ID:') -replace '^.*Game ID:\s*', ''
    if (-not $id) { Fail "Could not read a Wii disc from: $Disc" }
    if ($id.Trim() -ne $GameId) {
        Fail "This disc is $($id.Trim()), but only the USA release ($GameId) is supported so far."
    }
    Write-Host "Found Boom Blox ($id). Extracting, this takes about a minute..."
    Remove-Item -Recurse -Force "$Root\orig\extracted.tmp" -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force "$Root\orig" | Out-Null
    Run $Nodtool extract -q $Disc "$Root\orig\extracted.tmp"
    Move-Item "$Root\orig\extracted.tmp" "$Root\orig\extracted"
}
Copy-Item "$Root\orig\extracted\sys\main.dol" "$Root\orig\main.dol" -Force
Write-Host "OK"

# --- 4. Toolchain sources ----------------------------------------------------
Step 4 "Fetching DolRecomp and ModernGekko"
if (-not (Test-Path $Template)) {
    Run git clone -q --depth 1 https://github.com/ExpansionPak/ModernGekko-Template $Template
}
Run git -C $Template submodule update -q --init --recursive --depth 1

# Apply patches via git apply. Each patch is a no-op if already applied
# (detected by trying the reverse dry-run first).
function ApplyPatches([string]$Dir, [string]$Pattern) {
    $patches = Get-ChildItem $Pattern -ErrorAction SilentlyContinue | Sort-Object Name
    foreach ($p in $patches) {
        Push-Location $Dir
        try {
            # Already applied if the reverse can be checked cleanly
            git apply --check -R $p.FullName *>$null
            if ($LASTEXITCODE -eq 0) {
                Write-Host "  Already applied: $($p.Name)"
                continue
            }
            # Apply forward
            git apply $p.FullName *>$null
            if ($LASTEXITCODE -eq 0) {
                Write-Host "  Applied: $($p.Name)"
            } else {
                Write-Host "  Skipped (possibly already applied): $($p.Name)"
            }
        } finally {
            Pop-Location
        }
    }
}

ApplyPatches "$Template\lib\DolRecomp" "$Root\patches\dolrecomp-*.patch"
ApplyPatches "$Template\lib\ModernGekko\vendor\dolphin\DolRecomp" "$Root\patches\dolrecomp-*.patch"
ApplyPatches "$Template\lib\ModernGekko\vendor\dolphin" "$Root\patches\moderngekko-*.patch"
ApplyPatches "$Template\lib\ModernGekko" "$Root\patches\runner-*.patch"

# Junction (no elevated permissions, unlike symlinks) so the template finds
# the extracted game at extracted/BoomBlox.
New-Item -ItemType Directory -Force "$Template\extracted" | Out-Null
$Junction = "$Template\extracted\BoomBlox"
if (-not (Test-Path $Junction)) {
    cmd /c "mklink /J `"$Junction`" `"$Root\orig\extracted`"" | Out-Null
    if (-not (Test-Path $Junction)) { Fail "Failed to create junction at $Junction" }
    Write-Host "  Created junction: $Junction"
}
Write-Host "OK"

# --- 5. Toolchain build ------------------------------------------------------
Step 5 "Building the toolchain (about 10-20 minutes the first time)"

$Jobs         = [Environment]::ProcessorCount
$DolSrc       = "$Template\lib\DolRecomp"
$DolBuild     = "$DolSrc\build"
$MgSrc        = "$Template\lib\ModernGekko"
$MgBuild      = "$MgSrc\build"

Write-Host "Building DolRecomp..."
Run cmake -S $DolSrc -B $DolBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
Run cmake --build $DolBuild --target dolrecomp -j $Jobs

Write-Host "Building ModernGekko..."
Run cmake -S $MgSrc -B $MgBuild -G Ninja `
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
Run cmake --build $MgBuild --target moderngekko-port -j $Jobs

Write-Host "Building mods..."
& "$Root\tools\build-mods.ps1"
if ($LASTEXITCODE -ne 0) { Fail "build-mods.ps1 failed" }

Write-Host "OK ($(Elapsed) so far)"

# --- 6. Game -----------------------------------------------------------------
Step 6 "Recompiling the game (about 30 minutes the first time)"

$Port = "$MgBuild\moderngekko-port.exe"
Push-Location $Template
try {
    Run $Port build extracted/BoomBlox `
        --backend c --toolchain auto --output build/modules
} finally {
    Pop-Location
}

Write-Host ""
Write-Host "Done in $(Elapsed)." -ForegroundColor Green
Write-Host "Play with:  tools\run.ps1" -ForegroundColor Green
