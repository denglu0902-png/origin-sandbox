# SPDX-License-Identifier: MPL-2.0
param([string]$Engine = $(if ($env:UE_ROOT) { $env:UE_ROOT } else { "$env:ProgramFiles\Epic Games\UE_5.7" }))
$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$uat = "$Engine\Engine\Build\BatchFiles\RunUAT.bat"
& "$PSScriptRoot\FirstBuild.ps1" -Engine $Engine
& $uat BuildCookRun "-project=$root\Origin.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -map=/Engine/Maps/Entry -stage -pak -archive "-archivedirectory=$root\Builds" -unattended -utf8output
if ($LASTEXITCODE) {throw "Packaging failed with exit code $LASTEXITCODE"}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'StructureLab.cmd') -Destination (Join-Path $root 'Builds\Windows\承重练习场.cmd') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'RollLab.cmd') -Destination (Join-Path $root 'Builds\Windows\滚木练习场.cmd') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'WorkshopLab.cmd') -Destination (Join-Path $root 'Builds\Windows\工坊练习场.cmd') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'CargoLab.cmd') -Destination (Join-Path $root 'Builds\Windows\运输练习场.cmd') -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ProductionLab.cmd') -Destination (Join-Path $root 'Builds\Windows\生产练习场.cmd') -Force
