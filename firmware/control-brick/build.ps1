# Builds control_brick.uf2 with the portable tools in .tools (run ..\..\.tools\get-arm-toolchain.ps1 once first).
# pioasm (the I2S PIO program) is built once with the zig in .tools as the host C++ compiler.
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$tools = Resolve-Path (Join-Path $here '..\..\.tools')

$arm = Get-ChildItem $tools -Directory -Filter 'arm-gnu-toolchain-*' | Select-Object -First 1
$cmake = Get-ChildItem $tools -Directory -Filter 'cmake-*' | Select-Object -First 1
$env:PATH = "$($arm.FullName)\bin;$($cmake.FullName)\bin;$tools\ninja;$env:PATH"
$env:PICO_SDK_PATH = "$tools\pico-sdk"
$env:PICO_TOOLCHAIN_PATH = $arm.FullName

$pioasmDir = "$tools\pioasm-install\pioasm"
if (-not (Test-Path "$pioasmDir\pioasm.exe")) {
    $zig = "$tools\zig\ziglang\zig.exe"
    Set-Content "$tools\zig-cxx.cmd" "@`"$zig`" c++ %*"
    cmake -S "$tools\pico-sdk\tools\pioasm" -B "$tools\pioasm-build" -G Ninja -DCMAKE_BUILD_TYPE=Release `
        "-DCMAKE_CXX_COMPILER=$tools/zig-cxx.cmd" "-DCMAKE_INSTALL_PREFIX=$tools/pioasm-install" -DPIOASM_FLAT_INSTALL=1
    if ($LASTEXITCODE -ne 0) { throw 'pioasm configure failed' }
    cmake --build "$tools\pioasm-build"
    cmake --install "$tools\pioasm-build"
}

cmake -S $here -B "$here\build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-Dpioasm_DIR=$pioasmDir"
if ($LASTEXITCODE -ne 0) { throw 'cmake configure failed' }
ninja -C "$here\build"
if ($LASTEXITCODE -ne 0) { throw 'build failed' }

$python = if ($env:BENCH_PYTHON) { $env:BENCH_PYTHON } else { 'python' }
& $python "$here\..\bench-pico2\tools\elf2uf2.py" "$here\build\control_brick.elf" "$here\control_brick.uf2"
& $python "$here\tools\check_ram.py" "$here\build\control_brick.elf"
if ($LASTEXITCODE -ne 0) { throw 'core 1 calls into flash' }
arm-none-eabi-size "$here\build\control_brick.elf"
