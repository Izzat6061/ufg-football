# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$PreviousZip=(Join-Path $PSScriptRoot '../../../../outputs/UFG_Fotball_2026_v11_Classic_Source.zip'))
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$root=Split-Path $project -Parent
$assets=Join-Path $project 'app/src/main/assets'
function Locale([string]$Name){
  $map=@{};foreach($line in [IO.File]::ReadAllLines((Join-Path $assets "locale/$Name.ini"))){
    if(!$line -or $line.StartsWith('#') -or !$line.Contains('=')){continue}
    $at=$line.IndexOf('=');$key=$line.Substring(0,$at)
    if($Name -eq 'ru' -and $map.ContainsKey($key)){throw "Duplicate Russian key: $key"}
    $map[$key]=$line.Substring($at+1)
  };return $map
}
$en=Locale 'en';$ru=Locale 'ru'
foreach($key in $en.Keys){
  if(!$ru.ContainsKey($key) -or !$ru[$key]){throw "Russian text missing: $key"}
  $a=@([regex]::Matches($en[$key],'\{\d+\}')|ForEach-Object {$_.Value}|Sort-Object)
  $b=@([regex]::Matches($ru[$key],'\{\d+\}')|ForEach-Object {$_.Value}|Sort-Object)
  if(($a -join ',') -ne ($b -join ',')){throw "Russian placeholders differ: $key"}
}
if((Get-FileHash (Join-Path $assets 'locale/ru.ini')).Hash -ne (Get-FileHash (Join-Path $root 'upstream/League-Soccer-master/data/locale/ru.ini')).Hash){throw 'Russian packaged/source copies differ'}
Write-Output "PASS Russian: all $($en.Count) keys translated, no duplicates, placeholders and both source copies match."
Add-Type -AssemblyName System.IO.Compression.FileSystem
if(!(Test-Path -LiteralPath $PreviousZip)){throw 'V11 baseline ZIP required for no-colour verification'}
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path $PreviousZip).Path)
function Before([string]$Path){
  $entry=$zip.GetEntry('UFG_Fotball_2026_v11_Classic/'+$Path);if(!$entry){throw "Baseline entry missing: $Path"}
  $reader=[IO.StreamReader]::new($entry.Open(),[Text.Encoding]::UTF8);try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
}
try {
  $appearance='upstream/League-Soccer-master/src/onthepitch/pitchappearance.hpp'
  if((Before $appearance) -cne [IO.File]::ReadAllText((Join-Path $root $appearance))){throw 'Grass colour/reflectance function changed'}
  $procedural='upstream/League-Soccer-master/src/onthepitch/proceduralpitch.cpp'
  $old=Before $procedural;$new=[IO.File]::ReadAllText((Join-Path $root $procedural))
  function Diffuse([string]$Text){$start=$Text.IndexOf('Uint32 GetPitchDiffuseColor');$end=$Text.IndexOf('inline Uint32 GetPitchSpecularColor');return $Text.Substring($start,$end-$start)}
  if((Diffuse $old) -cne (Diffuse $new)){throw 'Grass RGB generation changed'}
  foreach($p in @('upstream/League-Soccer-master/src/onthepitch/mobilevectors.hpp','upstream/League-Soccer-master/src/onthepitch/ball.cpp','upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp')){
    if((Before $p) -cne [IO.File]::ReadAllText((Join-Path $root $p))){throw "V11 gameplay vector/physics changed: $p"}
  }
  $textures=Get-ChildItem -LiteralPath (Join-Path $assets 'media/textures') -Recurse -File | Where-Object {$_.FullName -match 'grass|pitch|perlin|seamless'}
  foreach($f in $textures){$p=$f.FullName.Substring($root.Length+1).Replace('\','/');$entry=$zip.GetEntry('UFG_Fotball_2026_v11_Classic/'+$p);if(!$entry){throw "Baseline grass texture missing $p"}
    $sha=[Security.Cryptography.SHA256]::Create();$stream=$entry.Open();try{$hash=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')}finally{$stream.Dispose();$sha.Dispose()}
    if($hash -ne (Get-FileHash $f.FullName).Hash){throw "Grass texture recoloured: $p"}
  }
  Write-Output "PASS no colour changes: exact V11 grass RGB function and $($textures.Count) source textures; only normal detail/gloss changed. V11 ball physics and input-vector mathematics unchanged."
}finally{$zip.Dispose()}
$donor='C:/Users/Sobirjon/Desktop/game/UnityFootBall_Match/Unity_FootBall-master/Assets/Resources'
foreach($pair in @(@('UI/UFG_SplashBackdrop.png','ufg_splash.png'),@('UI/UFG_StartBackground.png','ufg_ronaldo.png'),@('Audio/UI/UFG_StartupElectric.mp3','ufg_electric.mp3'))){
  if((Get-FileHash (Join-Path $donor $pair[0])).Hash -ne (Get-FileHash (Join-Path $assets $pair[1])).Hash){throw "Donor startup asset differs: $($pair[0])"}
}
Write-Output 'PASS donor startup backdrop, Ronaldo artwork and electric cue byte-identical.'
node (Join-Path $project 'tests/verify_control_font.js')
if($LASTEXITCODE){throw 'Native Cyrillic font coverage failed'}
node (Join-Path $project 'tests/verify_vector_scope.js') check
if($LASTEXITCODE){throw 'Animation/skeleton/Root Motion protection failed'}
