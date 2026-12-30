# SPDX-License-Identifier: MPL-2.0
[CmdletBinding()]
param(
    [string]$Symbols,
    [string[]]$Log,
    [ValidateRange(1,100)][int]$Limit=12,
    [switch]$RequirePass
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
if($RequirePass -and !$Log){throw 'Specify at least one smoke log with -RequirePass'}
if(!$Log -and !$Symbols){
    Get-Content -LiteralPath "$root\开发日志.md" -Encoding UTF8
    return
}
if($Symbols){
    # Search actual definitions on demand, with a small references fallback.
    # This is a navigation aid. Open the source before making a decision.
    $term=[regex]::new($Symbols,'IgnoreCase',[TimeSpan]::FromMilliseconds(250))
    $defs=[Collections.Generic.List[string]]::new()
    $refs=[Collections.Generic.List[string]]::new()
    $source=Join-Path $root 'Source\Origin'
    foreach($file in (Get-ChildItem -LiteralPath $source -File -Recurse | Sort-Object FullName)){
        if($file.Name -notmatch '\.(cpp|h|hpp|inl)$'){continue}
        $n=0
        foreach($line in [IO.File]::ReadLines($file.FullName)){
            $n++
            if(!$term.IsMatch($line) -or $line -match '^\s*(//|#)'){continue}
            $label=$file.FullName.Substring($source.Length+1)+':'+$n+' '+$line.Trim()
            if($label.Length -gt 164){$label=$label.Substring(0,161)+'...'}
            if($line -match '^\s*(?:(?:struct|class|namespace|enum)\s+\w+|(?:[\w:*&<>]+\s+)+[\w:~]+\s*\([^;{}]*\)\s*(?:const\s*)?(?:override\s*)?\{)'){
                $defs.Add($label)
            }else{$refs.Add($label)}
        }
    }
    "source=Source/Origin definitions~$($defs.Count) other~$($refs.Count) limit=$Limit"
    ($defs.ToArray()+$refs.ToArray()) | Select-Object -First $Limit
}
$bad='degenerate triangles|fatal error|OriginSmoke failure\b|ensure condition failed|assertion failed|unhandled exception|: error:|error (?:C|LNK|MSB|CS)\d+:|build failed|(?:World|OriginSmoke)\b.{0,100}?\bFAIL\b|(?:exception|error) in automationtool'
$keep='OriginSmoke \w+=PASS|World (?:structure edgeKg=|stress steps=|regions total=|dense objects=|precision wallVertices=|buffers full=|origin shifts=)|Origin exit via menu|Origin protected unreadable region|Origin save declined|BUILD SUCCESSFUL'
$failed=@()
foreach($inputPath in $Log){
    if(!(Test-Path -LiteralPath $inputPath -PathType Leaf)){throw "Log not found $inputPath"}
    $path=(Resolve-Path -LiteralPath $inputPath).Path
    $seen=@{}
    $samples=[Collections.Generic.List[string]]::new()
    $results=[Collections.Generic.Queue[string]]::new()
    $n=0
    $total=0
    $issues=0
    $pass=$false
    $closed=$false
    # UE keeps the active log open. Share reads with the writer and track a
    # partial run as incomplete until the final menu exit is present.
    $reader=[IO.StreamReader]::new([IO.File]::Open($path,'Open','Read','ReadWrite,Delete'),[Text.Encoding]::UTF8,$true)
    try{
        while($null -ne ($line=$reader.ReadLine())){
            $n++
            $problem=$line -match $bad
            if($problem){$tag=$Matches[0]}
            if(!$problem -and $line -notmatch $keep){continue}
            $message=$line -replace '^(?:\[[^\]]+\])*(?:LogTemp: Display: )?',''
            if($message.Length -gt 230){$message=$message.Substring(0,227)+'...'}
            if($problem){
                $issues++
                if(!$seen.ContainsKey($tag)){
                    $seen[$tag]=0
                    if($samples.Count -lt $Limit){$samples.Add("$n $message")}
                }
                $seen[$tag]++
            }else{
                if($line -match 'OriginSmoke result=PASS'){$pass=$true}
                if($line -match 'Origin exit via menu confirmation'){$closed=$true}
                $total++
                if($results.Count -eq $Limit){[void]$results.Dequeue()}
                $results.Enqueue("$n $message")
            }
        }
    }finally{$reader.Dispose()}
    $state=if($issues){'REVIEW'}elseif($pass -and $closed){'PASS'}else{'INCOMPLETE'}
    if($state -ne 'PASS'){$failed+=$path}
    "log=$path"
    "state=$state lines=$n signals=$total issues=$issues kinds=$($seen.Count)"
    $samples.ToArray()
    $results.ToArray()
}
if($RequirePass -and $failed.Count){throw "Review smoke logs $($failed -join ', ')"}
