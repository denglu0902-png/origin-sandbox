# SPDX-License-Identifier: MPL-2.0
param([switch]$Editor, [switch]$Stress, [switch]$Regions, [switch]$Dense, [switch]$Travel, [switch]$TwoCores, [switch]$Previous, [switch]$Structures, [switch]$Motion, [switch]$Production, [switch]$Cargo, [switch]$Workshop, [int]$TimeoutSeconds=240)
$ErrorActionPreference='Stop'
if($Dense -and !$Editor){throw "Use -Editor -Dense for the artificial delay test"}
if($Dense){$Regions=$true}
$root=(Resolve-Path "$PSScriptRoot\..").Path
$directory=Join-Path $root 'Builds\Windows'
$program=Join-Path $directory 'Origin.exe'
$store=Join-Path $directory 'Origin\Saved'
$initial=''
if ($Editor) {
    $program="$env:ProgramFiles\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe"
    $directory=$root
    $store=Join-Path $root 'Saved'
    $initial='"'+$root+'\Origin.uproject" -game -NoLiveCoding '
}
# Limit UE's view of available cores for this child process only.
if($TwoCores){$initial+='-corelimit=2 '}
$id=[Guid]::NewGuid().ToString("N").ToUpperInvariant()
$slots=Join-Path $store ("Automation\Worlds\"+$id)
$logdir=Join-Path $root 'Saved\Logs'
New-Item -ItemType Directory -Force -Path $logdir | Out-Null
if (Test-Path -LiteralPath $slots) { throw "Test folder already in use" }
Write-Output "Testing isolated world $id"
function Invoke-WorldTrial([string]$mode) {
    $log=Join-Path $logdir ("WorldRun-"+$id+"-"+$mode+".log")
    $settings=Join-Path $logdir ("WorldRun-"+$id+".ini")
    $regionFlag=if($Travel){' -TravelTrial '}elseif($Regions){' -RegionRun '}else{''}
    $argsForGame=$initial+$regionFlag+'-OriginSmoke -WorldRun -'+$mode+' -OriginWorldTest='+$id+' -GameUserSettingsINI="'+$settings+'" -windowed -ResX=1280 -ResY=720 -RenderOffscreen -ForceRes -NoHMD -unattended -nosplash -nosound -abslog="'+$log+'"'
    $test=Start-Process -FilePath $program -WorkingDirectory $directory -ArgumentList $argsForGame -WindowStyle Hidden -PassThru
    $end=(Get-Date).AddSeconds($TimeoutSeconds)
    while(!$test.HasExited -and (Get-Date) -lt $end) {
        Start-Sleep -Seconds 1
        if((Test-Path -LiteralPath $log) -and (Select-String -Path $log -Pattern 'OriginSmoke result=|Fatal error' -Quiet)) {
            if(!$test.WaitForExit(15000)){throw "Test did not confirm shutdown. See $log"}
            break
        }
    }
    if(!$test.HasExited -or $test.ExitCode -ne 0){throw "Unsuccessful game run. See $log"}
    Select-String -Path $log -Pattern 'World FAIL|Workshop resume|Cargo resume|Production resume|Rolling |World structure|World travel step=|World stress steps=|World regions total=|World dense objects=|World buffers full=|World origin shifts=|World precision wallVertices=|World background=|OriginSmoke world=|Origin world (loaded|saved)|OriginSmoke result=' | ForEach-Object {$_.Line}
    if(Select-String -Path $log -Pattern 'LogProceduralComponent: Warning:.*degenerate triangles|Fatal error|Ensure condition failed' -Quiet) {
        throw "Geometry or engine verification failed. See $log"
    }
    if($TwoCores -and !(Select-String -LiteralPath $log -Pattern 'CPU Page size=\d+, Cores=2\b' -Quiet)){
        throw "The engine did not confirm the two-core profile. See $log"
    }
    foreach($expected in 'OriginSmoke world=PASS','OriginSmoke result=PASS','Origin exit via menu confirmation'){
        if(!(Select-String -Path $log -SimpleMatch $expected -Quiet)){throw "Expected $expected. See $log"}
    }
}
if ($Workshop) {
    foreach($step in 'WorkshopWrite','WorkshopFeed','WorkshopFire','WorkshopShip','WorkshopCheck'){
        Invoke-WorldTrial $step
    }
    Write-Output "Workshop chain, persistence and dispatch PASS"
    return
}
if ($Cargo -and $Previous) {
    $prior=Join-Path $PSScriptRoot 'Fixtures\CargoV7'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldB.bin')).Hash -ne '26AF907E44F9AFC8DB0796DBD0E20A013E4403F9C88061A0F206C4CB09C96A2B' -or
       (Get-FileHash -LiteralPath (Join-Path $prior 'Regions\-1_0_B.bin')).Hash -ne '61051EAA6D58DF7AE39E27B0D891AA65369FA26C65A624C7EB2AB38214AD1B93'){
        throw 'Unexpected cargo fixture'
    }
    Copy-Item -LiteralPath $prior -Destination $slots -Recurse
    Invoke-WorldTrial 'CargoUnload'
    Invoke-WorldTrial 'CargoCheck'
    Write-Output "Format 7 cargo compatibility PASS"
    return
}
if ($Cargo) {
    foreach($stage in 'CargoWrite','CargoLift','CargoPark','CargoUnload','CargoCheck'){
        Invoke-WorldTrial $stage
    }
    Write-Output "Cargo storage, transport and recovery PASS"
    return
}
if ($Production -and $Previous) {
    $prior=Join-Path $PSScriptRoot 'Fixtures\ProductionV6'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldB.bin')).Hash -ne '4F62FE38ABA5B342A5267FC4FF24EFB99E9AAB0CA7FE74F8036284C093329DE7'){
        throw 'Unexpected production fixture'
    }
    Copy-Item -LiteralPath $prior -Destination $slots -Recurse
    Invoke-WorldTrial 'ProductionCheck'
    Write-Output "Format 6 production compatibility PASS"
    return
}
if ($Production) {
    Invoke-WorldTrial 'ProductionWrite'
    Invoke-WorldTrial 'ProductionRead'
    Invoke-WorldTrial 'ProductionCheck'
    Write-Output "Production and climate PASS"
    return
}
if ($Motion -and $Previous) {
    $prior=Join-Path $PSScriptRoot 'Fixtures\TimberV5'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldB.bin')).Hash -ne '253AEB07B221FFE80C8289E5F869954827F035F795BE9240DFD9F46DE51587A1'){
        throw 'Unexpected rolling fixture'
    }
    Copy-Item -LiteralPath $prior -Destination $slots -Recurse
    Invoke-WorldTrial 'MotionVerify'
    Write-Output "Format 5 timber compatibility PASS"
    return
}
if ($Motion) {
    Invoke-WorldTrial 'MotionWrite'
    Invoke-WorldTrial 'MotionRead'
    Invoke-WorldTrial 'MotionVerify'
    Write-Output "Rolling, impacts and recovery PASS"
    return
}
if ($Structures -and $Previous) {
    $prior=Join-Path $PSScriptRoot 'Fixtures\DropsV4'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldA.bin')).Hash -ne 'C8410FD570949EC3BC4ABD5C0375A1D5DFA86AA416F1D7CBE22803D124F0631B'){
        throw 'Unexpected loose items fixture'
    }
    Copy-Item -LiteralPath $prior -Destination $slots -Recurse
    Invoke-WorldTrial 'StructureCheck'
    Write-Output "Format 4 loose items compatibility PASS"
    return
}
if ($Structures) {
    Invoke-WorldTrial 'StructureWrite'
    Invoke-WorldTrial 'StructureRead'
    Invoke-WorldTrial 'StructureVerify'
    Invoke-WorldTrial 'StructureCheck'
    Write-Output "Load, stability, gravity and recovery PASS"
    return
}
if ($Previous -and $Travel) {
    # Legacy (format 3) camp and remote structures from the travel regression.
    $prior=Join-Path $PSScriptRoot 'Fixtures\TravelV3'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldA.bin')).Hash -ne 'F3CB8048873344A4663E062EB1EBF5238C12948BC4A0DA4195C466406A22337F'){
        throw 'Unexpected travel fixture'
    }
    New-Item -ItemType Directory -Path $slots | Out-Null
    foreach($name in 'WorldA.bin','Regions'){
        Copy-Item -LiteralPath (Join-Path $prior $name) -Destination $slots -Recurse
    }
    Invoke-WorldTrial 'TravelRead'
    Write-Output "Format 3 remote save compatibility PASS"
    return
}
if ($Previous) {
    # An isolated two-tree workshop created by the 0.20 Windows runtime.
    $prior=Join-Path $PSScriptRoot 'Fixtures\World020'
    if((Get-FileHash -LiteralPath (Join-Path $prior 'WorldB.bin')).Hash -ne '2EFA5E9EBE4E46BC89CBA1614C379786F8EC4F4810353A6B556F1F1B3257FB4C'){
        throw 'Unexpected regional fixture'
    }
    New-Item -ItemType Directory -Path $slots | Out-Null
    foreach($name in 'WorldA.bin','WorldB.bin','Regions'){
        Copy-Item -LiteralPath (Join-Path $prior $name) -Destination $slots -Recurse
    }
    Invoke-WorldTrial 'WorldRead'
    Write-Output "0.20 regional save compatibility PASS"
    return
}
if ($Travel) {
    Invoke-WorldTrial 'TravelDevice'
    Invoke-WorldTrial 'TravelWrite'
    Invoke-WorldTrial 'TravelRead'
    Write-Output "Distance, persistence and device profiles PASS"
    return
}
if ($Regions) {
    New-Item -ItemType Directory -Path $slots | Out-Null
    $legacy=Join-Path $slots 'WorldB.bin'
    $sample=Join-Path $PSScriptRoot 'Fixtures\World019.bin'
    if((Get-FileHash -LiteralPath $sample).Hash -ne '99A462089A6248A766650D2AF4BCFFA68D566F8539E8ADA8DD1CA6EC890FCAF9'){throw "Unexpected old fixture"}
    Copy-Item -LiteralPath $sample -Destination $legacy
    if($Dense){
        Invoke-WorldTrial 'RegionDense'
        Write-Output "Delayed region and dense models PASS"
        return
    }
    Invoke-WorldTrial 'RegionUpgrade'
    if((Get-FileHash -LiteralPath $sample).Hash -ne (Get-FileHash -LiteralPath $legacy).Hash){throw "First migration changed old file"}
    Invoke-WorldTrial 'RegionMany'
    Invoke-WorldTrial 'RegionReload'
    # Only these isolated copies are used for damage injection.
    $folder=Join-Path $slots 'Regions'
    $active=Join-Path $folder '0_0_B.bin'
    if(!(Test-Path -LiteralPath $active)){throw "Fixture missing a region"}
    [IO.File]::WriteAllBytes($active,[byte[]](1,2))
    [IO.File]::WriteAllBytes(($legacy+'.tmp'),[byte[]](3,4))
    Invoke-WorldTrial 'RegionFallback'
    foreach($side in @('A','B')){
        $distant=Join-Path $folder ("55_10_"+$side+".bin")
        if(!(Test-Path -LiteralPath $distant)){throw "Fixture missing a distant region"}
        [IO.File]::WriteAllBytes($distant,[byte[]](3,4))
    }
    $prior=(Get-FileHash -LiteralPath $legacy).Hash
    Invoke-WorldTrial 'RegionCold'
    if((Get-FileHash -LiteralPath $legacy).Hash -ne $prior){throw "Protected fixture changed"}
    Write-Output "Region migration and recovery PASS"
    return
}
if ($Stress) {
    Invoke-WorldTrial 'WorldStress'
    Write-Output "Long travel PASS"
    return
}
Invoke-WorldTrial 'WorldWrite'
$old=Join-Path $slots 'WorldA.bin'
$recent=Join-Path $slots 'WorldB.bin'
if(!(Test-Path -LiteralPath $old) -or !(Test-Path -LiteralPath $recent)){throw "Both generations must exist"}
Invoke-WorldTrial 'WorldRead'
# Alter only this run's GUID-prefixed fixtures. The player's Worlds/Main folder
# is neither opened nor used as the source of this test.
$bytes=[IO.File]::ReadAllBytes($recent)
$bytes[33]=$bytes[33] -bxor 17
[IO.File]::WriteAllBytes($recent,$bytes)
Invoke-WorldTrial 'WorldBackup'
[IO.File]::WriteAllBytes($old,[byte[]](3,7,9))
$prior=(Get-FileHash -LiteralPath $recent).Hash
Invoke-WorldTrial 'WorldDamaged'
if((Get-Item -LiteralPath $old).Length -ne 3 -or (Get-FileHash -LiteralPath $recent).Hash -ne $prior){throw "Damaged fixture changed"}
Write-Output "Cross-process recovery PASS"
