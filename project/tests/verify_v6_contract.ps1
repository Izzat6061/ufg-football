param([Parameter(Mandatory=$true)][string]$OriginalZip)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $OriginalZip).Path)
$prefix='UFG_Fotball_2026_Mobile_v6/'
function StreamHash($stream){$sha=[Security.Cryptography.SHA256]::Create();try{[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()}finally{$sha.Dispose()}}
function NormalizeRenderEdit([string]$path,[string]$text){
    $text=$text.Replace("`r`n","`n")
    $text=[regex]::Replace($text,'(?ms)^[ \t]*// UFG_MOBILE_LINEUP_BEGIN\n.*?^[ \t]*// UFG_MOBILE_LINEUP_END[ \t]*\n?','')
    $text=[regex]::Replace($text,"`n{3,}","`n`n")
    if($path.EndsWith('humanoidbase.cpp')){
        $text=$text.Replace('#include "mobile_metrics.hpp"'+"`n",'').Replace('  ufg::metrics::Scope metric(ufg::metrics::Skin);'+"`n",'')
        $text=$text.Replace("  skinRotations.clear();`n  skinRotations.reserve(joints.size());`n  for (const auto& joint : joints) skinRotations.emplace_back(joint.orientation);`n`n",'')
        $text=[regex]::Replace($text,'skinRotations\[([^\r\n]+)\]\.Rotate\((\w+)\);','$2.Rotate(joints[$1].orientation);')
    }elseif($path.EndsWith('humanoidbase.hpp')){
        $text=$text.Replace('#include "systems/graphics/skinrotation.hpp"'+"`n",'').Replace('  std::vector<SkinRotation> skinRotations;'+"`n",'')
    }elseif($path.EndsWith('/touchgamepad.cpp')){
        $text=$text.Replace("  // The Canvas already filters the dead zone and thumb travel. Keep only a`n  // short native edge filter: full running intent reaches 97% in two ticks.`n  const float gain = (targetDirection.coords[0] == 0 && targetDirection.coords[1] == 0) ? 0.90f : 0.82f;",
          "  // At the native 100-Hz input cadence this reaches 90% in ~30 ms. Neutral`n  // (thumb release) responds in 1-2 ticks so defenders don't keep running.`n  const float gain = (targetDirection.coords[0] == 0 && targetDirection.coords[1] == 0) ? 0.82f : 0.52f;")
    }elseif($path.EndsWith('/match.cpp')){
        $text=$text.Replace("#ifdef __ANDROID__`n  // Follow the ball continuously: the designated receiver can jump many`n  // metres on a pass. Framing, FOV, height and distance remain unchanged.`n  playerBias = 0.0f;`n#endif`n",'')
        $text=$text.Replace("#ifndef __ANDROID__`n  ballPos += GetDesignatedPossessionPlayer()->GetDirectionVec() * 1.0f;`n#endif",'  ballPos += GetDesignatedPossessionPlayer()->GetDirectionVec() * 1.0f;')
        $text=$text.Replace("#ifdef __ANDROID__`n    weight *= 0.95f; // ~100ms mean history, avoiding abrupt pass handovers.`n#else`n    weight *= 0.89f;`n#endif",'    weight *= 0.89f;')
        $text=$text.Replace("#ifndef __ANDROID__`n  // Android presents an opaque native Canvas broadcast slate during these`n  // same two pre-kickoff seconds. Keep its normal camera in place underneath.`n",'')
        $text=$text.Replace("  }  // end if !pause`n#endif`n`n  // tactics debug","  }  // end if !pause`n`n  // tactics debug")
    }
    return $text
}
$records=[Collections.Generic.List[object]]::new();$exceptions=0
try{
 foreach($entry in $zip.Entries){
    if(!$entry.FullName.StartsWith($prefix)-or !$entry.Name){continue}
    $p=$entry.FullName.Substring($prefix.Length)
    $protect=$p -match '^upstream/League-Soccer-master/src/(onthepitch/|base/math/|data/|league/|menu/career/|menu/league/|hid/touchgamepad\.|systems/graphics/objects/graphics_camera\.)' -or $p -match '^project/app/src/main/assets/(databases/|media/(?!shaders/))'
    if(!$protect){continue}
    $after=Join-Path $root $p
    if(!(Test-Path -LiteralPath $after)){throw "Protected file missing: $p"}
    $input=$entry.Open();try{$beforeHash=StreamHash $input}finally{$input.Dispose()}
    $afterHash=(Get-FileHash -LiteralPath $after -Algorithm SHA256).Hash.ToLowerInvariant()
    $status='byte-identical'
    if($beforeHash-ne $afterHash){
      if($p -notmatch '/(match\.(cpp|hpp)|team\.(cpp|hpp)|touchgamepad\.cpp|humanoidbase\.(cpp|hpp))$'){throw "Protected code or asset changed: $p"}
      $reader=[IO.StreamReader]::new($entry.Open());try{$before=$reader.ReadToEnd()}finally{$reader.Dispose()}
      $current=[IO.File]::ReadAllText($after)
      if((NormalizeRenderEdit $p $current) -cne (NormalizeRenderEdit $p $before)){throw "Change outside the approved scoped mobile blocks: $p"}
      $status='only verified render-cache / Android camera-follow / mobile input and lineup blocks';$exceptions++
    }
    $records.Add([ordered]@{file=$p;before=$beforeHash;after=$afterHash;status=$status})
 }
}finally{$zip.Dispose()}
$records | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $root 'project/verification/protected_v6.json') -Encoding utf8
Write-Output "PASS: $($records.Count) protected v6 files checked; $exceptions scoped render/intro/camera-follow exceptions; all other physics, AI, camera framing, animations, models, stadium, textures, audio PCM and database files preserved."
