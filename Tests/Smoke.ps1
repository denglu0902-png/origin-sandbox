# SPDX-License-Identifier: MPL-2.0
param([int]$TimeoutSeconds=300,[switch]$Display,[switch]$Reload,[switch]$TwoK,[switch]$Practice,[switch]$Rolling,[switch]$Production,[switch]$Cargo,[switch]$Workshop,[switch]$Simple)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$exe=Join-Path $root 'Builds\Windows\Origin.exe'
if (!(Test-Path $exe)) {throw "Package the game with Tools\Package.ps1 first"}
$log=Join-Path $root ("Saved\Logs\PackagedSmoke-"+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.log')
New-Item -ItemType Directory -Path (Split-Path $log) -Force | Out-Null
# Keep test display settings separate from the player's saved preferences.
$testIni=Join-Path $root 'Saved\OriginDisplayTest.ini'
$launch='-OriginSmoke -RenderOffscreen -ForceRes -NoHMD -unattended -nosplash -nosound -abslog="'+$log+'"'
if ($Display -or $Reload) {
    $launch+=' -OriginSection -GameUserSettingsINI="'+$testIni+'"'
    if ($Display) { $launch+=' -OriginDisplay -windowed -ResX=1280 -ResY=720' }
    else { if (!(Test-Path $testIni)) { throw "Run Smoke.ps1 -Display before -Reload" } }
} else {
    $launch+=' -GameUserSettingsINI="'+(Join-Path $root 'Saved\OriginGameplayTest.ini')+'" -windowed'
    if ($TwoK) { $launch+=' -OriginSection -ResX=2560 -ResY=1440' }
    else { $launch+=' -ResX=1280 -ResY=720' }
}
if ($Simple) { $Workshop=$true; $launch+=' -OriginSimpleLab' }
if ($Workshop) { $Practice=$true; $launch+=' -OriginWorkshopLab' }
if ($Cargo) { $Practice=$true; $launch+=' -OriginCargoLab' }
if ($Production) { $Practice=$true; $launch+=' -OriginProductionLab' }
if ($Rolling) { $Practice=$true; $launch+=' -OriginRollLab' }
if ($Practice) { $launch+=' -OriginStructureLab' }
$proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList $launch -WindowStyle Hidden -PassThru
$limit=(Get-Date).AddSeconds($TimeoutSeconds)
while ((Get-Date) -lt $limit) {
    Start-Sleep -Seconds 2
    if (Test-Path $log) {
        $result=Select-String -Path $log -Pattern 'OriginSmoke result=|Fatal error|Log file closed' | Select-Object -First 1
        if ($result) {
            Write-Output $result.Line
            if($result.Line -match 'OriginSmoke result=PASS'){
                if (!$proc.WaitForExit(20000)) {throw "Exit confirmation did not close the game"}
                if ($proc.ExitCode -ne 0 -or !(Select-String -Path $log -SimpleMatch 'Origin exit via menu confirmation')) {
                    throw "Menu exit check failed. See $log"
                }
                if($Practice){
                    if(!(Select-String -Path $log -SimpleMatch 'OriginSmoke practice=PASS')){throw "Practice failed. See $log"}
                    Write-Output "Isolated practice PASS"
                    return
                }
                if (!(Select-String -Path $log -SimpleMatch 'OriginSmoke motor=PASS')) {
                    throw "Motor preview failed. See $log"
                }
                if (!(Select-String -Path $log -SimpleMatch 'OriginSmoke drag=PASS')) {
                    throw "Assembly drag test failed. See $log"
                }
                if ($Display -and !(Select-String -Path $log -SimpleMatch 'OriginSmoke display=PASS')) {
                    throw "Resolution switch failed. See $log"
                }
                if (($Display -or $Reload) -and !(Select-String -Path $log -SimpleMatch 'OriginSmoke section=PASS viewport=3840x2160 speed=75')) {
                    throw "Saved 4K configuration not applied. See $log"
                }
                if ($TwoK -and !(Select-String -Path $log -SimpleMatch 'OriginSmoke section=PASS viewport=2560x1440')) {
                    throw "2K section test failed. See $log"
                }
                if(Select-String -Path $log -Pattern 'LogProceduralComponent: Warning:.*degenerate triangles|Fatal error|Ensure condition failed' -Quiet) {
                    throw "Geometry or engine verification failed. See $log"
                }
                Write-Output "Menu exit PASS"
                return
            }
            throw "Game test failed. See $log"
        }
    }
    if ($proc.HasExited -and $proc.ExitCode -ne 0) {throw "Launch failed with exit code $($proc.ExitCode)"}
}
throw "No test result before timeout. See $log"
