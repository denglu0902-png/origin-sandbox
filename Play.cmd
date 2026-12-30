@rem SPDX-License-Identifier: MPL-2.0
@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" set "UE_ROOT=%~1"
if not defined UE_ROOT set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.7"
pwsh.exe -NoProfile -File "%~dp0Tools\FirstBuild.ps1" -Engine "%UE_ROOT%"
if errorlevel 1 (
  echo Build failed. Check PowerShell 7 and Saved\Logs\FirstBuild.log
  pause
  exit /b 1
)
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Origin.uproject" -game -NoLiveCoding -nohmd -windowed -ResX=1280 -ResY=720
