$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
function Read-Locale([string]$Path,[switch]$AllowDuplicates) {
    $values=@{}
    foreach($line in [IO.File]::ReadAllLines($Path)){
        if($line -match '^\s*([^;#\s][^=]*?)\s*=\s*(.*)$'){
            $key=$matches[1].Trim()
            if($values.ContainsKey($key) -and !$AllowDuplicates){throw "Duplicate locale key: $key"}
            $values[$key]=$matches[2]
        }
    }
    return $values
}
$english=Read-Locale (Join-Path $root 'app\src\main\assets\locale\en.ini') -AllowDuplicates
$uzbek=Read-Locale (Join-Path $root 'app\src\main\assets\locale\uz.ini')
foreach($key in $english.Keys){
    if(!$uzbek.ContainsKey($key)){throw "Missing Uzbek key: $key"}
    $expected=@([regex]::Matches($english[$key],'%\d*\$?[sdif]|\{\d+\}') | ForEach-Object {$_.Value} | Sort-Object)
    $actual=@([regex]::Matches($uzbek[$key],'%\d*\$?[sdif]|\{\d+\}') | ForEach-Object {$_.Value} | Sort-Object)
    if(($expected -join '|') -ne ($actual -join '|')){throw "Format placeholders differ: $key"}
}
$copy=Join-Path (Split-Path $root -Parent) 'upstream\League-Soccer-master\data\locale\uz.ini'
if((Get-FileHash $copy).Hash -ne (Get-FileHash (Join-Path $root 'app\src\main\assets\locale\uz.ini')).Hash){throw 'The two Uzbek locale copies differ'}
Write-Output "PASS: $($english.Count) English locale keys have Uzbek translations; placeholders and packaged/source copies agree."
