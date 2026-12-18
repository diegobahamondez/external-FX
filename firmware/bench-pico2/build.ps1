# Builds bench_pico2.uf2 with the portable tools in .tools (run ..\..\.tools\get-arm-toolchain.ps1 once first).
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$tools = Resolve-Path (Join-Path $here '..\..\.tools')

$arm = Get-ChildItem $tools -Directory -Filter 'arm-gnu-toolchain-*' | Select-Object -First 1
$cmake = Get-ChildItem $tools -Directory -Filter 'cmake-*' | Select-Object -First 1
$env:PATH = "$($arm.FullName)\bin;$($cmake.FullName)\bin;$tools\ninja;$env:PATH"
$env:PICO_SDK_PATH = "$tools\pico-sdk"
$env:PICO_TOOLCHAIN_PATH = $arm.FullName

cmake -S $here -B "$here\build" -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'cmake configure failed' }
ninja -C "$here\build"
if ($LASTEXITCODE -ne 0) { throw 'build failed' }

$python = if ($env:BENCH_PYTHON) { $env:BENCH_PYTHON } else { 'python' }
& $python "$here\tools\elf2uf2.py" "$here\build\bench_pico2.elf" "$here\bench_pico2.uf2"
arm-none-eabi-size "$here\build\bench_pico2.elf"
