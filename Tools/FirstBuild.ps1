# SPDX-License-Identifier: MPL-2.0
[CmdletBinding()]
param(
    [string]$Engine = $(if ($env:UE_ROOT) { $env:UE_ROOT } else { "$env:ProgramFiles\Epic Games\UE_5.7" }),
    [switch]$CheckOnly,
    [switch]$RebuildMaterials
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$build = Join-Path $Engine 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $root 'Origin.uproject'
$ready = (Test-Path -LiteralPath $build) -and (Test-Path -LiteralPath $editor)
if ($CheckOnly) { return $ready }
if (!$ready) { throw "Unreal Engine 5.7 not found in '$Engine'. Pass -Engine or set UE_ROOT." }
$logs = Join-Path $root 'Saved\Logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$log = Join-Path $logs 'FirstBuild.log'
Set-Content -LiteralPath $log -Value "Building OriginEditor $(Get-Date -Format s)"
function Invoke-MaterialScript([string]$Name, [string[]]$Outputs) {
    Write-Host "Creating materials with $Name ..."
    $scriptPath = (Join-Path $PSScriptRoot $Name).Replace('\', '/')
    # Texture import uses Slate. Load the full editor offscreen for that step.
    $mode = if ($Name -eq 'surfaces.py') {
        @("-ExecutePythonScript=$scriptPath", '-RenderOffscreen', '-NoSourceControl')
    } else {
        @('-run=pythonscript', "-script=$scriptPath")
    }
    & $editor $project @mode -unattended -nullrhi -stdout -nosplash -nosound -NoLiveCoding 2>&1 |
        Out-File -LiteralPath $log -Append
    if ($LASTEXITCODE) { throw "$Name failed with exit code $LASTEXITCODE. See $log" }
    foreach ($asset in $Outputs) {
        if (!(Test-Path -LiteralPath "$root\Content\$asset.uasset")) { throw "Missing $asset after $Name. See $log" }
    }
}
$surfaces = foreach ($name in 'pine_bark','forest_ground_04','dark_rock_02','fine_grained_wood','brown_leather','mossy_rock') {
    "Surfaces\M_$name"
    foreach ($kind in 'Diffuse','nor_dx') {
        $texture = $name + '_' + $kind
        if (!(Test-Path -LiteralPath "$root\Art\$texture.jpg")) { throw "Missing Art\$texture.jpg" }
        "Surfaces\$texture"
    }
}
Push-Location -LiteralPath $root
try {
    Write-Host "Building OriginEditor. Log: $log"
    & $build OriginEditor Win64 Development "-Project=$project" -WaitMutex 2>&1 | Out-File -LiteralPath $log -Append
    if ($LASTEXITCODE) { throw "Build failed with exit code $LASTEXITCODE. See $log" }
    if ($RebuildMaterials -or !(Test-Path -LiteralPath "$root\Content\M_Forest.uasset")) {
        Invoke-MaterialScript 'material.py' @('M_Forest')
    }
    $missing = $surfaces | Where-Object { !(Test-Path -LiteralPath "$root\Content\$_.uasset") }
    if ($RebuildMaterials -or $missing) {
        Invoke-MaterialScript 'surfaces.py' $surfaces
    }
    if ($RebuildMaterials -or $missing -or !(Test-Path -LiteralPath "$root\Content\Surfaces\M_cut_wood.uasset")) {
        Invoke-MaterialScript 'cut_wood.py' @('Surfaces\M_cut_wood')
    }
    Add-Content -LiteralPath $log -Value "Build and material ready"
    Write-Host 'Build and materials ready.'
} finally {
    Pop-Location
}
