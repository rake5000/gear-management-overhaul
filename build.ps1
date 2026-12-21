[CmdletBinding()]
param([string]$Zig = 'zig', [switch]$RunTests)
$ErrorActionPreference = 'Stop'
$source = $PSScriptRoot
$build = Join-Path $source 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$dll = Join-Path $build 'Rake5000GearManagementOverhaul.dll'
$core = Join-Path $build 'gear_management.o'
& $Zig cc -c -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror -DGMO_STANDALONE_PICKER (Join-Path $source 'gear_management.c') -o $core
if ($LASTEXITCODE -ne 0) { throw 'Plugin core build failed.' }
# Capture native diagnostics as text so Windows PowerShell cannot stop on
# an include-chain line before the compiler reports the actual error.
function Invoke-PickerCompiler([string[]]$CompilerArgs) {
    $ErrorActionPreference = 'Continue'
    $PSNativeCommandUseErrorActionPreference = $false
    $output = @(& $Zig @CompilerArgs 2>&1 | ForEach-Object { $_.ToString() })
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        $reason = $output | Where-Object { $_ -match '(?:fatal\s+)?error\s*:' } | Select-Object -First 1
        if (-not $reason) { $reason = $output | Where-Object { $_.Trim() } | Select-Object -Last 1 }
        throw "Zig C++ exited ${code}: $reason"
    }
    $output | Write-Output
}

$picker = Join-Path $source 'standalone_picker'
$pickerSources = @('standalone.cpp', 'core\game.cpp', 'core\gui.cpp', 'equipment\entries.cpp', 'equipment\grid.cpp') | ForEach-Object { Join-Path $picker $_ }
Invoke-PickerCompiler -CompilerArgs (@('c++', '-shared', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-Wall', '-Wextra', '-I', $picker, '-I', (Join-Path $source 'third_party\dk2ml'), $core) + $pickerSources + @('-o', $dll))

if ($RunTests) {
    foreach ($test in @('test_copying', 'test_presets', 'test_slot_visibility', 'test_preset_input')) {
        $exe = Join-Path $build ($test + '.exe')
        $optimization = if ($test -eq 'test_preset_input') { '-O0' } else { '-O2' }
        & $Zig cc -target x86_64-windows-gnu $optimization -Wall -Wextra -Werror (Join-Path $source ($test + '.c')) -o $exe
        if ($LASTEXITCODE -ne 0) { throw "Could not build $test." }
        if ($test -eq 'test_presets') {
            & $exe (Join-Path $build 'preset-test')
        } else {
            & $exe
        }
        if ($LASTEXITCODE -ne 0) { throw "$test failed." }
    }
    $pickerTest = Join-Path $build 'test_standalone_picker.exe'
    Invoke-PickerCompiler -CompilerArgs @('c++', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', (Join-Path $source 'test_standalone_picker.cpp'), '-o', $pickerTest)
    & $pickerTest
    if ($LASTEXITCODE -ne 0) { throw 'Standalone picker test failed.' }
}

$package = Join-Path $build 'package'
New-Item -ItemType Directory -Force -Path $package | Out-Null
Copy-Item -Path (Join-Path $source 'package\*') -Destination $package -Recurse -Force

Write-Output "Built $dll"
