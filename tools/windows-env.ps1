# Shared by setup.ps1, run.ps1 and package.ps1 (dot-source it):
#   . "$PSScriptRoot\windows-env.ps1"; Enter-VsEnv
#
# Enters the Visual Studio x64 build environment (vswhere + vcvars64.bat, as
# DolRecomp's and other DolRecomp/ModernGekko games' Windows CI do), and puts
# Visual Studio's bundled Clang first on PATH for the game module (as Zelda64Recomp
# and UnleashedRecomp do): generated game code runs much faster built with Clang
# than with MSVC.

# Game module code generation, following the ModernGekko recomp guide's tuned
# Windows builds (and WMXIX's): -O3 (--opt-level) and x86-64-v3 (AVX2, BMI,
# MOVBE; any x86 CPU from 2013-15 on). Their larger loop budget and call depth
# (-DDOLRECOMP_C_LOOP_CYCLE_BUDGET=4096 -DDOLRECOMP_C_MAX_CALL_DEPTH=128) did not
# help here: no change at first, slightly slower later. CMake takes CFLAGS when
# it configures the module.
$ModuleOptLevel = '3'
$ModuleCFlags = '-march=x86-64-v3'

# Direct calls between chunks (patches/dolrecomp-direct-chunk-calls.patch):
# generated code calls a function in another chunk directly instead of going
# back to the dispatcher, while the runtime marks that chunk safe (verified, no
# mod hook, no idle-skip PC). About +34% FPS here (docs/windows-performance.md).
# moderngekko-port includes this variable in its module cache key.
if (-not $env:DOLRECOMP_C_DIRECT_CALLS) { $env:DOLRECOMP_C_DIRECT_CALLS = '1' }

# Game modules are built under a short root (the ModernGekko recomp guide's
# advice): each module's build folder carries an 81-character cache key, and
# the Windows compiler and linker stop at 260 characters. moderngekko-port's
# cache key does not include CFLAGS, so the folder is named after them: new
# flags build a new module instead of reusing the old one.
$flagsTag = [BitConverter]::ToString(
    [Security.Cryptography.SHA1]::Create().ComputeHash(
        [Text.Encoding]::UTF8.GetBytes("$ModuleOptLevel|$ModuleCFlags"))).Replace('-', '').Substring(0, 8).ToLower()
$ModulesDir = if ($env:BOOMBLOX_MODULES) { $env:BOOMBLOX_MODULES } else {
    "$env:LOCALAPPDATA\boomblox-recomp\modules-$flagsTag"
}

$VsComponents = @(
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
    'Microsoft.VisualStudio.Component.VC.Llvm.Clang'
)

function Find-Vs {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { return $null }
    # -products * also finds the standalone Build Tools, which vswhere skips by default.
    & $vswhere -latest -products * -requires $VsComponents -property installationPath |
        Select-Object -First 1
}

function Enter-VsEnv {
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64' -and (Get-Command clang -ErrorAction SilentlyContinue)) {
        return
    }
    $vs = Find-Vs
    if (-not $vs) {
        Write-Host @"
error: Visual Studio 2022 (or its Build Tools) with these components is needed:
  - Desktop development with C++ (MSVC)
  - C++ Clang Compiler for Windows
Install them from an admin PowerShell:
  winget install Microsoft.VisualStudio.2022.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Llvm.Clang --includeRecommended"
or, if Visual Studio is already installed, open the Visual Studio Installer,
choose Modify, and tick "C++ Clang Compiler for Windows".
"@ -ForegroundColor Red
        exit 1
    }
    $vcvars = "$vs\VC\Auxiliary\Build\vcvars64.bat"
    foreach ($line in (cmd /c "`"$vcvars`" >nul 2>&1 && set")) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
        }
    }
    $env:PATH = "$vs\VC\Tools\Llvm\x64\bin;$env:PATH"
}
