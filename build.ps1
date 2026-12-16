[CmdletBinding()]
param([string]$Zig = 'zig', [switch]$RunTests)
$ErrorActionPreference = 'Stop'
$source = $PSScriptRoot
$build = Join-Path $source 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$dll = Join-Path $build 'Rake5000GearManagementOverhaul.dll'
& $Zig cc -shared -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $source 'gear_management.c') -o $dll
if ($LASTEXITCODE -ne 0) { throw 'Plugin build failed.' }

if ($RunTests) {
    foreach ($test in @('test_copying', 'test_presets', 'test_preset_input')) {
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
}

$package = Join-Path $build 'package'
$gui = Join-Path $package 'gui'
New-Item -ItemType Directory -Force -Path $gui | Out-Null
Copy-Item -LiteralPath (Join-Path $source 'package\gui\equipment_picker.xml') -Destination $gui -Force
Copy-Item -LiteralPath (Join-Path $source 'package\mod.xml') -Destination $package -Force

$equipment = Join-Path $package 'equipment'
New-Item -ItemType Directory -Force -Path $equipment | Out-Null
Copy-Item -LiteralPath (Join-Path $source 'package\equipment\gmo_empty.xml') -Destination $equipment -Force

$waypoints = Join-Path $package 'action_waypoints'
New-Item -ItemType Directory -Force -Path $waypoints | Out-Null
Copy-Item -LiteralPath (Join-Path $source 'package\equipment\gmo_crowbar.xml') -Destination $equipment -Force
Copy-Item -LiteralPath (Join-Path $source 'package\action_waypoints\gmo_crowbar.xml') -Destination $waypoints -Force
$bar = ([xml](Get-Content (Join-Path $equipment 'gmo_crowbar.xml') -Raw)).Equipment.Crowbar
$action = ([xml](Get-Content (Join-Path $waypoints 'gmo_crowbar.xml') -Raw)).ActionWaypoints.wp
if ($bar.name -cne 'GMO_Crowbar' -or $bar.inventoryBinding -cne 'SupportGear1' -or
    $action.equipment -cne $bar.name -or $action.type -cne 'CROWBAR') { throw 'Invalid GMO Crowbar package.' }

Write-Output "Built $dll"
