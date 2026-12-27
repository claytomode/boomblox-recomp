#!/usr/bin/env pwsh
# Build the mods in mods/ and install them into runtime/user/Mods.
# Called by setup.ps1 and run.ps1; a no-op when up to date.
$ErrorActionPreference = 'Stop'

$Root = Split-Path $PSScriptRoot -Parent
$Mg   = "$Root\third_party\ModernGekko-Template\lib\ModernGekko"

New-Item -ItemType Directory -Force "$Root\runtime\user\Mods" | Out-Null

foreach ($dir in Get-ChildItem "$Root\mods" -Directory) {
    $name = $dir.Name
    $out  = "$Root\build\mods\$name"

    if (-not (Test-Path "$out\build.ninja")) {
        cmake -S $dir.FullName -B $out -G Ninja `
            -DCMAKE_BUILD_TYPE=Release `
            -DMODERNGEKKO_SOURCE_DIR="$Mg" | Out-Null
    }
    cmake --build $out | Out-Null

    foreach ($mgm in Get-ChildItem "$out\*.mgm" -ErrorAction SilentlyContinue) {
        $dest = "$Root\runtime\user\Mods\$($mgm.Name)"
        Remove-Item $dest -Recurse -Force -ErrorAction SilentlyContinue
        Copy-Item $mgm.FullName $dest -Recurse
    }
}
