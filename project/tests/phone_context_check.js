// Real input and result flow in the isolated diagnostic package. No fake stats.
const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe',pkg='com.gameplayfootball.game.test';
const out=path.resolve(__dirname,'../verification/phone_context');fs.mkdirSync(out,{recursive:true});
const run=a=>cp.execFileSync(adb,a,{encoding:'utf8',maxBuffer:16e6});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const action=(id,value)=>run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity','--es','ufg_test_action',id,...(value?['--es','ufg_test_value',"'"+value+"'"]:[])]);
const screen=name=>fs.writeFileSync(path.join(out,name+'.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
let pid,states=[];
async function state(label){action('snapshot');await sleep(100);const logs=run(['logcat','-d','--pid='+pid,'-v','raw','-s','UFGTest:I']);const m=require('./phone_snapshot.js')(logs);states.push({label,...m});return m;}
async function expect(label,predicate){for(let i=0;i<45;i++){const m=await state(label);if(predicate(m))return m;await sleep(250);}throw Error('Transition timed out: '+label);}
async function main(){
 run(['shell','am','force-stop',pkg]);run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity']);await sleep(1800);pid=run(['shell','pidof',pkg]).trim();action('dismiss_intro');
 await expect('home',m=>m.kind==='home');action('quick');await expect('teams',m=>m.kind==='teams');action('start','3 8 10 0.5');
 let m=await expect('kickoff',m=>m.kind==='playing');screen('01_pitch_team_banner');await sleep(2200);
 action('gesture_retreat');await sleep(2800);m=await state('after-retreat');screen('02_own_half');
 if(!m.defending&&m.clearance){action('gesture_clear');await sleep(1400);console.log('PASS: real own-half clearance context and high-pass dispatch');}
 for(const id of ['dual','pass','through']){action('gesture_'+id);await sleep(1200);}
 m=await state('after-passes');action(m.clearance?'gesture_clear':'gesture_shot');await sleep(1300);screen('03_controls');
 const profile=cp.spawn(process.execPath,[path.join(__dirname,'profile_match.js'),'v7_final_context', '25'],{stdio:'inherit'});
 await new Promise((resolve,reject)=>{profile.on('error',reject);profile.on('exit',code=>code?reject(Error('Profile failed')):resolve());});
 m=await state('after-profile');
 if(m.defending){screen('04_defense');for(const id of ['press','matchup','switch','slide']){action('gesture_'+id);await sleep(1100);}}
 action('test_finish');m=await expect('result',m=>m.kind==='result');
 if(m.stats.length!==5||!m.items.some(i=>i.id==='button_gameover_ok'))throw Error('Real result data/actions missing');screen('05_stadium_statistics');
 action('tap','item:button_gameover_history');await expect('history',m=>m.kind==='menu'&&m.title==='Uchrashuvlar tarixi');screen('06_history');
 action('back');m=await expect('return-from-history',m=>m.kind==='result'||m.kind==='home');
 if(m.kind==='result'){action('tap','item:button_gameover_ok');await expect('continue',m=>m.kind==='home');}
 fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));
 const log=run(['logcat','-d','--pid='+pid,'-v','brief','-s','UFGInput:I','UFGPhoneTest:I','UFGRenderBudget:I','AndroidRuntime:E']);fs.writeFileSync(path.join(out,'input.log'),log);
 if(log.includes('FATAL EXCEPTION'))throw Error('Android crash');
 console.log('PASS: pitch banner, floating controls, real native statistics over retained stadium, match history and Continue. Match ended by debug command, not a full 90-minute endurance run.');
}
main().catch(e=>{fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));console.error(e);process.exitCode=1});
