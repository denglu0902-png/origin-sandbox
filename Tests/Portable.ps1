# SPDX-License-Identifier: MPL-2.0
param([string]$Version='0.28.0',[switch]$VerifyOnly)
$ErrorActionPreference='Stop'
if($Version -notmatch '^\d+\.\d+\.\d+$'){throw 'Invalid numeric version'}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$archive=Join-Path $root "Builds\Origin-$Version-Win64.zip"
if($VerifyOnly){
    # Compare compressed bytes as streams without extracting a second runtime.
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $runtime=Join-Path $root 'Builds\Windows'
    $zip=[IO.Compression.ZipFile]::OpenRead($archive)
    $prefix="Origin-$Version/"
    $seen=@{}
    $verified=0
    try{
        foreach($file in $zip.Entries){
            if(!$file.FullName.StartsWith($prefix)){throw "Unexpected root $($file.FullName)"}
            $name=$file.FullName.Substring($prefix.Length)
            if($name -match '(^/|[:\\]|(^|/)(\.{1,2}|Saved|Tests|Logs|Worlds)(/|$))' -or $seen.ContainsKey($name)){
                throw "Unexpected file $name"
            }
            $seen[$name]=$true
            $stream=$file.Open()
            try{
                if($name -eq '试玩说明.txt'){
                    $reader=[IO.StreamReader]::new($stream)
                    try{
                        $note=$reader.ReadToEnd()
                        if(!$note.Contains($Version) -or !$note.Contains('Regions')){throw 'Incomplete player instructions'}
                    }finally{$reader.Dispose()}
                    continue
                }
                $source=Join-Path $runtime $name
                if((Get-FileHash -InputStream $stream).Hash -ne (Get-FileHash -LiteralPath $source).Hash){
                    throw "Runtime mismatch $name"
                }
                $verified++
            }finally{$stream.Dispose()}
        }
    }finally{$zip.Dispose()}
    foreach($expected in '承重练习场.cmd','滚木练习场.cmd','生产练习场.cmd','运输练习场.cmd','工坊练习场.cmd','Origin.exe','Origin/Binaries/Win64/Origin.exe','Origin/Content/Paks/Origin-Windows.pak','Origin/Content/Paks/Origin-Windows.ucas','Origin/Content/Paks/Origin-Windows.utoc','试玩说明.txt'){
        if(!$seen.ContainsKey($expected)){throw "Missing entry $expected"}
    }
    Write-Output "Verified $verified runtime files + instructions without extraction PASS"
    return
}
$logdir=Join-Path $root 'Saved\Logs'
New-Item -ItemType Directory -Force -Path $logdir | Out-Null
$id=[Guid]::NewGuid().ToString('N').ToUpperInvariant()
$folder=Join-Path $root ("Saved\Automation\Portable\"+$id)
if(Test-Path -LiteralPath $folder){throw 'Test location already exists'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($archive,$folder)
$dir=Join-Path $folder "Origin-$Version"
$exe=Join-Path $dir 'Origin.exe'
if(Test-Path -LiteralPath (Join-Path $dir 'Origin\Saved')){throw 'Archive includes user data'}
foreach($name in 'Origin.exe','Origin\Binaries\Win64\Origin.exe','Origin\Content\Paks\Origin-Windows.pak','Origin\Content\Paks\Origin-Windows.ucas'){
    $original=Get-FileHash -LiteralPath (Join-Path $root ('Builds\Windows\'+$name))
    if((Get-FileHash -LiteralPath (Join-Path $dir $name)).Hash -ne $original.Hash){throw "Packaged runtime mismatch $name"}
}
function Start-OriginProbe([string]$mode,[string]$log){
    $arguments="-OriginSmoke -WorldRun -$mode -OriginWorldTest=$id "+'-GameUserSettingsINI="'+$log+'.ini" -FORCELOGFLUSH -windowed -ResX=1280 -ResY=720 -RenderOffscreen -ForceRes -NoHMD -unattended -nosplash -nosound -abslog="'+$log+'"'
    # Keep the initial world empty long enough to boot a second engine
    # under load. The smoke driver advances a maximum of .05 s per frame.
    if($mode -eq 'WorldWrite'){$arguments+=' -ExecCmds="t.MaxFPS 10"'}
    return Start-Process -FilePath $exe -WorkingDirectory $dir -ArgumentList $arguments -WindowStyle Hidden -PassThru
}
$first=Join-Path $logdir "Portable-$id-First.log"
$second=Join-Path $logdir "Portable-$id-Second.log"
Write-Output "Testing two windows with empty, shared sandbox $id"
$primary=Start-OriginProbe 'WorldWrite' $first
$deadline=(Get-Date).AddSeconds(45)
while((Get-Date) -lt $deadline -and !$primary.HasExited){
    if((Test-Path -LiteralPath $first) -and (Select-String -LiteralPath $first -SimpleMatch 'UEngine::LoadMap Load map complete' -Quiet)){break}
    Start-Sleep -Milliseconds 100
}
if(!(Test-Path -LiteralPath $first) -or !(Select-String -LiteralPath $first -SimpleMatch 'UEngine::LoadMap Load map complete' -Quiet)){
    throw "First window did not launch correctly. See $first"
}
# The second launch reuses the existing read-only assertion before the first
# window creates the first save. No corrupt files are present in this test.
$observer=Start-OriginProbe 'WorldDamaged' $second
if(!$observer.WaitForExit(90000) -or !$primary.WaitForExit(90000)){throw 'Portable runtime did not exit in time'}
if(Select-String -LiteralPath $second -SimpleMatch 'Origin world loaded generation=' -Quiet){
    throw "The observer missed the empty-world interval. See $first and $second"
}
foreach($log in $first,$second){
    if(!(Select-String -LiteralPath $log -SimpleMatch 'OriginSmoke result=PASS' -Quiet) -or
       (Select-String -LiteralPath $log -Pattern 'World FAIL|Fatal error|degenerate triangles|Ensure condition failed' -Quiet)){
        throw "Portable check failed. See $log"
    }
}
if(!(Select-String -LiteralPath $second -SimpleMatch 'World PASS protect both damaged slots' -Quiet) -or
   (Select-String -LiteralPath $second -SimpleMatch 'Origin world saved generation' -Quiet) -or
   !(Select-String -LiteralPath $first -SimpleMatch 'Origin world saved generation=2' -Quiet)){
    throw 'Could not confirm a single writer'
}
Write-Output "Zip extraction, hash checks, two windows and isolated writer PASS"

# Exercise the production path without OriginSmoke in the extracted copy.
# This directory did not exist before this run and contains no player world.
$world=Join-Path $dir 'Origin\Saved\Worlds\Main'
if(Test-Path -LiteralPath $world){throw 'Expected no live world in the extracted test copy'}
foreach($run in 1,2){
    $log=Join-Path $logdir "Portable-$id-CleanBoot$run.log"
    $arguments='-seconds=3 -windowed -ResX=1280 -ResY=720 -RenderOffscreen -ForceRes -NoHMD -unattended -nosplash -nosound -abslog="'+$log+'"'
    $game=Start-Process -FilePath $exe -WorkingDirectory $dir -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(!$game.WaitForExit(65000) -or $game.ExitCode -ne 0){throw "Normal clean boot did not exit cleanly. See $log"}
    if(!(Select-String -LiteralPath $log -SimpleMatch "Origin world saved generation=$run" -Quiet)){throw "Normal exit save missing. See $log"}
    if($run -eq 2 -and !(Select-String -LiteralPath $log -SimpleMatch 'Origin world loaded generation=1 fallback=0' -Quiet)){throw "Normal restart failed. See $log"}
    (Select-String -LiteralPath $log -Pattern 'Origin world (loaded|saved)').Line
}
if(!(Test-Path -LiteralPath (Join-Path $world 'WorldA.bin')) -or !(Test-Path -LiteralPath (Join-Path $world 'WorldB.bin'))){throw 'A normal world generation is missing'}
Write-Output "Two normal launches and exit autosave PASS"
