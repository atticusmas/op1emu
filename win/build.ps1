# Builds op1emu.exe at the repository root (the batch emulator and the live view's, no JIT).
#   win/build.ps1            -O3, x86-64-v3, link-time optimisation
#   win/build.ps1 -Native    -march=native instead of x86-64-v3
#   win/build.ps1 -NoLto     no -flto (a quick build)
# The compiler: $env:CC, then clang on PATH, then the one Visual Studio ships (found with vswhere).
param([switch]$Native, [switch]$NoLto)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Find-Clang {
    if ($env:CC) { return $env:CC }
    $c = Get-Command clang -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    $pf = ${env:ProgramFiles(x86)}
    $vw = Join-Path $pf 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vw) {
        $vs = & $vw -latest -products * -property installationPath | Select-Object -First 1
        if ($vs) {
            $p = Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang.exe'
            if (Test-Path -LiteralPath $p) { return $p }
        }
    }
    throw 'no clang found (set CC, put clang on PATH, or install the Visual Studio LLVM tools)'
}

$cc = Find-Clang
$arch = if ($Native) { '-march=native' } else { '-march=x86-64-v3' }
$flags = @('-O3', $arch)
if (-not $NoLto) { $flags += @('-flto', '-fuse-ld=lld') }
# signed overflow wraps, as the Makefile has it on every host (its comment says why; --self-test rnd checks it)
$flags += @('-fwrapv', '-g', '-w', '-I', 'win/include', '-I', 'core', '-I', 'src', '-include', 'win/win_compat.h')
$src = @('src/emu.c', 'src/devices.c', 'src/hle.c', 'src/rom.c', 'src/hle_fs.c', 'src/hle_dev.c', 'src/hle_input.c',
         'src/selftest.c', 'src/usbmidi.c', 'src/live.c', 'src/timing.c', 'src/timing_cpu.c', 'src/parity.c', 'src/wbuf.c', 'src/msi.c', 'src/msi_sync.c', 'core/bfin-sim.c', 'win/win_compat.c', '-lws2_32', '-lwinmm')

Push-Location -LiteralPath $root
try {
    Write-Host "$cc $($flags -join ' ') -o op1emu.exe ..."
    & $cc @flags -o op1emu.exe @src
    if ($LASTEXITCODE -ne 0) { throw "compile failed (status $LASTEXITCODE)" }
} finally { Pop-Location }
