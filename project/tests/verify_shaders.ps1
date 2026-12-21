# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Browser = 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe',[string]$Zig=$env:UFG_ZIG)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$out = Join-Path $root 'verification\shaders'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$sources = @{}
foreach ($name in @('simple','lighting','ambient','zphase','postprocess','overlay')) {
    foreach ($ext in @('vert','frag')) {
        $sources["$name.$ext"] = [IO.File]::ReadAllText((Join-Path $root "app\src\main\assets\media\shaders\$name.$ext"))
    }
}
$sources['mobile.frag'] = [IO.File]::ReadAllText((Join-Path $root 'app\src\main\assets\media\shaders\mobile.frag'))
$sources['mobile.v20_15.frag']=[IO.File]::ReadAllText((Join-Path (Split-Path $root -Parent) 'history/pre_efcamera_20_16/project/app/src/main/assets/media/shaders/mobile.frag'))
$materialOut=Join-Path $root 'verification/materials'
New-Item -ItemType Directory -Force -Path $materialOut | Out-Null
if(!$Zig){throw 'Pass -Zig <zig.exe> to compile the production material-specialization oracle.'}
$gameRoot=Split-Path $root -Parent
& $Zig c++ -std=c++17 -O2 ('-I'+(Join-Path $gameRoot 'upstream/League-Soccer-master/src')) (Join-Path $PSScriptRoot 'UFGMaterialShaderTest.cpp') -o (Join-Path $materialOut 'materials.exe')
if($LASTEXITCODE){throw 'Material specialization oracle failed to compile'}
& (Join-Path $materialOut 'materials.exe') $materialOut (Join-Path $root 'app/src/main/assets/media/shaders/simple.vert') (Join-Path $root 'app/src/main/assets/media/shaders/mobile.frag')
if($LASTEXITCODE){throw 'Material specialization oracle failed'}
foreach($kind in @('static','player','pitch','atlas','vat')){foreach($ext in @('vert','frag')){
    $name="mobile_$kind.$ext";$sources[$name]=[IO.File]::ReadAllText((Join-Path $materialOut $name))
}}
$sources['mobile.previous.frag'] = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'history\pre_camera_perf\mobile.frag'))
$sources['mobile.v20_9.frag'] = [IO.File]::ReadAllText((Join-Path (Split-Path $root -Parent) 'history/pre_camera_body_20_10/project/app/src/main/assets/media/shaders/mobile.frag'))
Add-Type -AssemblyName System.Drawing
$photoOriginal=[Drawing.Bitmap]::new((Join-Path $root 'app\src\main\assets\media\textures\pitch\seamlessgrass08.png'))
$photo=[Drawing.Bitmap]::new(256,256,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$photoGraphics=[Drawing.Graphics]::FromImage($photo)
$photoGraphics.DrawImage($photoOriginal,0,0,256,256)
$photoGraphics.Dispose();$photoOriginal.Dispose()
$locked=$photo.LockBits([Drawing.Rectangle]::new(0,0,256,256),[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
$photoBytes=[byte[]]::new(256*256*4)
[Runtime.InteropServices.Marshal]::Copy($locked.Scan0,$photoBytes,0,$photoBytes.Length)
$photo.UnlockBits($locked);$photo.Dispose()
$sources['pitch.photo.bgra']=[Convert]::ToBase64String($photoBytes)
$canvas=[IO.File]::ReadAllText((Join-Path $root 'jni\mobile_canvas.cpp'))
$shadow=[IO.File]::ReadAllText((Join-Path $root 'jni\mobile_shadows.cpp'))
foreach($pair in @(@('vs','vert'),@('fs','frag'))){
    $literal=[regex]::Match($canvas,('const char\* '+$pair[0]+'="((?:[^"\\]|\\.)*)";')).Groups[1].Value
    if(!$literal){throw 'Native canvas shader missing'}
    $sources['controls.'+$pair[1]]= ('"'+$literal+'"') | ConvertFrom-Json
    $shadowLiteral=[regex]::Match($shadow,('const char\* '+$pair[0]+'="((?:[^"\\]|\\.)*)";')).Groups[1].Value
    if(!$shadowLiteral){throw 'Native contact shadow shader missing'}
    $sources['shadows.'+$pair[1]]= ('"'+$shadowLiteral+'"') | ConvertFrom-Json
    $pressureLiteral=[regex]::Matches($shadow,('const char\* '+$pair[0]+'="((?:[^"\\]|\\.)*)";'))[1].Groups[1].Value
    if(!$pressureLiteral){throw 'Native pressure marker shader missing'}
    $sources['pressure.'+$pair[1]]= ('"'+$pressureLiteral+'"') | ConvertFrom-Json
}
$json = $sources | ConvertTo-Json -Compress
$reference=@{}
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'reference_shaders') -File) {
    $reference[$file.Name]=[IO.File]::ReadAllText($file.FullName)
}
$referenceJson=$reference | ConvertTo-Json -Compress
$script = @'
const results=[];
try {
 const gl=document.createElement('canvas').getContext('webgl2');
 if(!gl)throw Error('WebGL2 unavailable');
 const ext=gl.getExtension('EXT_color_buffer_float');
 function source(s,packed,gamma=true){
  s=s.replace(/#version[^\n]*\n/,'');
  for(let i=0;i<3;i++)s=s.replace('out vec4 stdout'+i+';','layout(location = '+i+') out vec4 stdout'+i+';');
  s=s.replace('out vec4 stdout;','layout(location = 0) out vec4 stdout;');
  return '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DShadow;\n#define texture2D texture\n'+(packed?'#define UFG_PACKED_BUFFERS 1\n':'')+(gamma?'#define UFG_LINEAR_OUTPUT 1\n':'')+s;
 }
 function compile(type,s){const shader=gl.createShader(type);gl.shaderSource(shader,s);gl.compileShader(shader);if(!gl.getShaderParameter(shader,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(shader));return shader;}
 for(const gamma of [false,true])for(const packed of [false,true])for(const name of ['simple','lighting','ambient','zphase','postprocess','overlay','mobile','controls','shadows','pressure']){
  const p=gl.createProgram();
  gl.attachShader(p,compile(gl.VERTEX_SHADER,source(SOURCES[(name==='mobile'?'simple':name)+'.vert'],packed,gamma)));
  gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(SOURCES[name+'.frag'],packed,gamma)));
  gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(name+': '+gl.getProgramInfoLog(p));
  results.push('PASS link '+name+' '+(packed?'packed':'float')+' '+(gamma?'shader gamma':'hardware gamma'));gl.deleteProgram(p);
 }
 if(!ext)throw Error('Float framebuffer extension unavailable on this host');
 function target(internal,format){const t=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,t);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);gl.texImage2D(gl.TEXTURE_2D,0,internal,64,32,0,format,gl.HALF_FLOAT,null);return t;}
 for(const formats of [[[gl.RGBA16F,gl.RGBA],[gl.RGBA16F,gl.RGBA],[gl.R16F,gl.RED]],[[gl.RGBA16F,gl.RGBA],[gl.RG16F,gl.RG]]]){
  const f=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,f);const attachments=[];
  formats.forEach((fmt,i)=>{const a=gl.COLOR_ATTACHMENT0+i;gl.framebufferTexture2D(gl.FRAMEBUFFER,a,gl.TEXTURE_2D,target(...fmt),0);attachments.push(a);});gl.drawBuffers(attachments);
  if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Compact framebuffer incomplete');
  if(gl.getError()!==gl.NO_ERROR)throw Error('GL error creating compact framebuffer');results.push('PASS compact MRT '+formats.length);
 }
 // Independent equivalence check: original sixteen nearest taps vs four
 // bilinear taps, including clamp-to-edge and fractional upscale coordinates.
 let seed=42;const random=()=>((seed=(1664525*seed+1013904223)>>>0)/4294967296);
 let comparisons=0,maxError=0;
 for(const [w,h] of [[1,1],[2,3],[17,11],[64,32]]){
  const data=Array.from({length:w*h},()=>random()*2-1);
  const at=(x,y)=>data[Math.max(0,Math.min(h-1,y))*w+Math.max(0,Math.min(w-1,x))];
  const linear=(x,y)=>{x-=.5;y-=.5;let ix=Math.floor(x),iy=Math.floor(y),a=x-ix,b=y-iy;return at(ix,iy)*(1-a)*(1-b)+at(ix+1,iy)*a*(1-b)+at(ix,iy+1)*(1-a)*b+at(ix+1,iy+1)*a*b;};
  for(let n=0;n<5000;n++){
   const x=n%4===0?.5:random()*w,y=n%5===0?h-.5:random()*h;let original=0;
   for(let i=0;i<4;i++)for(let j=0;j<4;j++)original+=at(Math.floor(x-1.5+i),Math.floor(y-1.5+j))/16;
   const bx=Math.floor(x-1.5)+1,by=Math.floor(y-1.5)+1;
   const optimized=(linear(bx,by)+linear(bx+2,by)+linear(bx,by+2)+linear(bx+2,by+2))/4;
   maxError=Math.max(maxError,Math.abs(original-optimized));comparisons++;
  }
 }
 if(maxError>1e-12)throw Error('Box filter changed: '+maxError);
 results.push('PASS 4x4 filter equivalence '+comparisons+' cases; max error '+maxError);
 // PITCH_MATERIAL_TEST
 // PRODUCTION_PIPELINE
 // CONTACT_SHADOW_TEST
 // CROWD_PALETTE_TEST
 // PRESSURE_MARK_TEST
 // GAMMA_EQUIVALENCE_TEST
 // PITCH_CLARITY_TEST
 // PLAYER_CLARITY_TEST
 document.getElementById('result').textContent='ALL PASS\n'+results.join('\n');
}catch(e){document.getElementById('result').textContent='FAIL\n'+results.join('\n')+'\n'+e.stack;}
'@
$script=$script.Replace('// PRODUCTION_PIPELINE',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'shader_pipeline_test.js')))
$script=$script.Replace('// PITCH_MATERIAL_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'pitch_shader_test.js')))
$script=$script.Replace('// CONTACT_SHADOW_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'shadow_shader_test.js')))
$script=$script.Replace('// CROWD_PALETTE_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'crowd_palette_shader_test.js')))
$script=$script.Replace('// PRESSURE_MARK_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'pressure_marker_shader_test.js')))
$script=$script.Replace('// GAMMA_EQUIVALENCE_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'gamma_equivalence_shader_test.js')))
$script=$script.Replace('// PITCH_CLARITY_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'pitch_clarity_shader_test.js')))
$script=$script.Replace('// PLAYER_CLARITY_TEST',[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'player_clarity_shader_test.js')))
$script=$script.Replace('document.getElementById(''result'').textContent=''ALL PASS', [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'performance_equivalence_shader_test.js'))+"`n document.getElementById('result').textContent='ALL PASS")
$script=$script.Replace('document.getElementById(''result'').textContent=''ALL PASS', [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'material_specialization_shader_test.js'))+"`n document.getElementById('result').textContent='ALL PASS")
$html = '<!doctype html><meta charset="utf-8"><pre id="result">RUNNING</pre><img id="before"><img id="after"><script>const SOURCES=' + $json + ';const REFERENCE='+$referenceJson+';' + $script + '</script>'
$page = Join-Path $out 'shader_test.html'
[IO.File]::WriteAllText($page,$html,[Text.UTF8Encoding]::new($false))
$url = [Uri]::new($page).AbsoluteUri
$stdout = Join-Path $out 'result.html'
$stderr = Join-Path $out 'browser.log'
$profile = Join-Path $out 'profile'
$process = Start-Process -FilePath $Browser -WindowStyle Hidden -PassThru -Wait -ArgumentList @('--headless=new','--no-first-run','--no-default-browser-check','--disable-extensions','--disable-background-networking','--enable-webgl','--use-angle=swiftshader','--enable-unsafe-swiftshader',('--user-data-dir="'+$profile+'"'),'--dump-dom',('"'+$url+'"')) -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$result = Get-Content -Raw -LiteralPath $stdout
$match = [regex]::Match($result,'<pre id="result">([\s\S]*?)</pre>')
$report = [System.Net.WebUtility]::HtmlDecode($match.Groups[1].Value)
$report | Set-Content -LiteralPath (Join-Path $out 'RESULT.txt') -Encoding UTF8
Write-Output $report
foreach ($name in @('before','after')) {
    $picture=[regex]::Match($result,'<img id="'+$name+'" src="data:image/png;base64,([^"]+)"')
    if($picture.Success) { [IO.File]::WriteAllBytes((Join-Path $out ($name+'.png')),[Convert]::FromBase64String($picture.Groups[1].Value)) }
}
if (!$report.StartsWith('ALL PASS')) { throw 'Shader validation failed; see verification/shaders' }
