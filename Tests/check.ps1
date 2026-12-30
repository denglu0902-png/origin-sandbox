# SPDX-License-Identifier: MPL-2.0
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
New-Item -ItemType Directory -Force ../Intermediate/Tests | Out-Null
cl.exe /nologo /EHsc /std:c++20 /W4 /WX /Fo:../Intermediate/Tests/Chop.obj /Fe:../Intermediate/Tests/Chop.exe Chop.cpp
if($LASTEXITCODE){throw "Compile failed"}
& ../Intermediate/Tests/Chop.exe
if($LASTEXITCODE){throw "Chop test failed"}
Write-Host "Chop OK"
cl.exe /nologo /EHsc /std:c++20 /W4 /WX /Fo:../Intermediate/Tests/Systems.obj /Fe:../Intermediate/Tests/Systems.exe Systems.cpp
if($LASTEXITCODE){throw "Systems compile failed"}
& ../Intermediate/Tests/Systems.exe
if($LASTEXITCODE){throw "Systems test failed"}
Write-Host "Terrain, clay extraction, effort, workbench, wood layers, face cuts, tool progression, shape stacks, mortise and tenon, transfers, kiln construction and firing OK"
cl.exe /nologo /EHsc /std:c++20 /W4 /WX /Fo:../Intermediate/Tests/Motor.obj /Fe:../Intermediate/Tests/Motor.exe Motor.cpp
if($LASTEXITCODE){throw "Motor compile failed"}
& ../Intermediate/Tests/Motor.exe
if($LASTEXITCODE){throw "Motor test failed"}
Write-Host "Motor load, coast, stall, power, rate independence and invalid plate data OK"
} finally {
    Pop-Location
}
