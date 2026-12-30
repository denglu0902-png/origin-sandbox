# SPDX-License-Identifier: MPL-2.0
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$tool=Join-Path $root 'Tools\Context.ps1'
$sample=Join-Path $root ('Saved\Automation\Context\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $sample | Out-Null
$log=Join-Path $sample 'fixture.log'
if(((& $tool) -join "\n") -ne ((Get-Content -LiteralPath "$root\开发日志.md" -Encoding UTF8) -join "\n")){throw 'Current dev log is not complete'}
if(!((& $tool -Symbols 'SaveWorld' -Limit 1) -match 'WorldSave.cpp:\d+ bool AOriginWalker::SaveWorld')){throw 'Source lookup failed'}
$success='OriginSmoke world=PASS','OriginSmoke result=PASS','Origin exit via menu confirmation'
Set-Content -LiteralPath $log -Encoding UTF8 -Value $success
if(!((& $tool -Log $log -RequirePass) -match 'state=PASS lines=3 signals=3 issues=0')){throw 'Clean run not detected'}
$writer=[IO.File]::Open($log,'Create','Write','ReadWrite')
try{
    $bytes=[Text.Encoding]::UTF8.GetBytes('OriginSmoke result=PASS')
    $writer.Write($bytes,0,$bytes.Length)
    $writer.Flush()
    if(!((& $tool -Log $log) -match 'state=INCOMPLETE')){throw 'Missing menu exit not detected'}
}finally{$writer.Dispose()}
$noisy=@('LogProceduralComponent: Warning: 25 degenerate triangles')*300
Set-Content -LiteralPath $log -Encoding UTF8 -Value ($noisy+@('World FAIL seam')+$success)
$before=(Get-FileHash -LiteralPath $log).Hash
$out=& $tool -Log $log -Limit 1
if(!($out -match 'state=REVIEW lines=304 signals=3 issues=301 kinds=2') -or $out.Count -gt 4){throw 'A late success hid warnings or the output was not bounded'}
$rejected=$false
try{& $tool -Log $log -RequirePass | Out-Null}catch{$rejected=$_.Exception.Message -like 'Review smoke logs*'}
if(!$rejected -or (Get-FileHash -LiteralPath $log).Hash -ne $before){throw 'Noisy success was accepted or source changed'}
'Context tests PASS'
