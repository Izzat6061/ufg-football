// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/verification/pitch_v20_8');
fs.mkdirSync(out,{recursive:true});
const source='upstream/League-Soccer-master/src/onthepitch/proceduralpitch.cpp';
const current=fs.readFileSync(path.join(root,source),'utf8');
const previous=fs.readFileSync(path.join(root,'history/pre_visual_room_20_8',source),'utf8');
function extract(s,signature){let at=s.indexOf(signature);if(at<0)throw Error('Missing production '+signature);let begin=s.indexOf('{',at),depth=1,i=begin+1;for(;i<s.length&&depth;i++){if(s[i]==='{')depth++;if(s[i]==='}')depth--;}if(depth)throw Error('Unclosed production function');return s.slice(at,i);}
const oldGrade=extract(fs.readFileSync(path.join(root,'history/pre_visual_room_20_8/upstream/League-Soccer-master/src/onthepitch/pitchappearance.hpp'),'utf8'),'inline RGB MobileGrass').replace('inline RGB MobileGrass','inline pitchappearance::RGB BaselineMobileGrass');
const diffuse=s=>extract(s,'Uint32 GetPitchDiffuseColor');
if((diffuse(current).match(/overlay \*= 1\.18f/g)||[]).length!==1)throw Error('Expected one production neutral-chalk boost');
// Hold the new grass grade/vignette fixed while isolating the chalk ink lift.
const unlifted=diffuse(current).replace('GetPitchDiffuseColor','UnliftedDiffuse').replace('overlay *= 1.18f','overlay *= 1.0f');
const fixture=oldGrade+'\n#define __ANDROID__\n'+diffuse(previous).replace('GetPitchDiffuseColor','PreviousDiffuse').replace('pitchappearance::MobileGrass','BaselineMobileGrass')+'\n'+diffuse(current).replace('GetPitchDiffuseColor','CurrentDiffuse')+'\n'+unlifted+'\n#undef __ANDROID__\n'+diffuse(previous).replace('GetPitchDiffuseColor','PreviousDesktopDiffuse')+'\n'+diffuse(current).replace('GetPitchDiffuseColor','CurrentDesktopDiffuse');
fs.writeFileSync(path.join(out,'pitch_diffuse_fixture.hpp'),fixture);
const shader=fs.readFileSync(path.join(root,'project/app/src/main/assets/media/shaders/mobile.frag'));
if(!shader.equals(fs.readFileSync(path.join(root,'upstream/League-Soccer-master/data/media/shaders/mobile.frag'))))throw Error('Shader copies differ');
const zig=process.argv[2];if(!zig)throw Error('Zig path argument required');
const env={...process.env,ZIG_GLOBAL_CACHE_DIR:process.env.ZIG_GLOBAL_CACHE_DIR||path.join(root,'project/verification/zig-global'),ZIG_LOCAL_CACHE_DIR:process.env.ZIG_LOCAL_CACHE_DIR||path.join(root,'project/verification/zig-local'),TEMP:path.join(root,'project/verification/temp'),TMP:path.join(root,'project/verification/temp')};
for(const d of [env.ZIG_GLOBAL_CACHE_DIR,env.ZIG_LOCAL_CACHE_DIR,env.TEMP])fs.mkdirSync(d,{recursive:true});
function run(file,args){const p=cp.spawnSync(file,args,{cwd:root,env,encoding:'utf8'});process.stdout.write(p.stdout||'');process.stderr.write(p.stderr||'');if(p.status!==0)throw Error(file+' failed '+p.status);}
const exe=path.join(out,'pitch_visual.exe');
run(zig,['c++','-std=c++17','-O2','-Iupstream/League-Soccer-master/src','-Ideps/SDL2_image/src','-I'+out,'project/tests/UFGPitchVisualTest.cpp','-o',exe]);
run(exe,['project/app/src/main/assets/media/textures/pitch/seamlessgrass08.png','project/app/src/main/assets/media/textures/pitch/overlay.png',path.join(out,'before.bmp'),path.join(out,'after.bmp')]);
console.log('PASS synchronized production shader copies and extracted diffuse fixture, protected pre-v20.8 sources read only.');
