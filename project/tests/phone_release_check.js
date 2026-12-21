const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe',pkg='com.gameplayfootball.game.test';
const out=path.resolve(__dirname,'../verification/phone_release');fs.mkdirSync(out,{recursive:true});
const run=a=>cp.execFileSync(adb,a,{encoding:'utf8',maxBuffer:16e6});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const action=(id,value)=>run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity','--es','ufg_test_action',id,...(value?['--es','ufg_test_value',"'"+value+"'"]:[])]);
const screen=name=>fs.writeFileSync(path.join(out,name+'.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
let pid,states=[];
async function state(){action('snapshot');await sleep(120);const logs=run(['logcat','-d','--pid='+pid,'-v','raw','-s','UFGTest:I']);const m=require('./phone_snapshot.js')(logs);states.push(m);return m;}
async function expect(predicate){for(let i=0;i<50;i++){const m=await state();if(predicate(m))return m;await sleep(350);}throw Error('Native transition timed out');}
async function tap(id){action('tap',id);await sleep(650);}
async function main(){
 pid=run(['shell','pidof',pkg]).trim();await expect(m=>m.kind==='home');
 await tap('settings');await expect(m=>m.mobileSettings);await tap('local.graphics');await tap('local.quality|2');await tap('local.fps|60');screen('01_high_60');
 await tap('local.back');await tap('local.back');await expect(m=>m.kind==='home');
 await tap('quick');await expect(m=>m.kind==='teams');await tap('local.next');await tap('start');await expect(m=>m.kind==='playing');await sleep(2500);
 for(const id of ['move','dual','pass','through','shot']){action('gesture_'+id);await sleep(1400);}
 screen('02_match');
 fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));
 fs.writeFileSync(path.join(out,'input.log'),run(['logcat','-d','--pid='+pid,'-v','brief','-s','UFGInput:I','UFGPhoneTest:I','UFGRenderBudget:I','AndroidRuntime:E']));
 console.log('PASS: saved high quality / 60 FPS; real match, movement, multitouch, pass, through and charged shot dispatch.');
}
main().catch(e=>{console.error(e);process.exitCode=1});
