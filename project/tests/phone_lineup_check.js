const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe',pkg='com.gameplayfootball.game.test';
const out=path.resolve(__dirname,'../verification/phone_lineup');fs.mkdirSync(out,{recursive:true});
const run=a=>cp.execFileSync(adb,a,{encoding:'utf8',maxBuffer:16e6});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const action=(id,value)=>run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity','--es','ufg_test_action',id,...(value?['--es','ufg_test_value',"'"+value+"'"]:[])]);
const screen=name=>fs.writeFileSync(path.join(out,name+'.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
let pid,states=[];
async function state(label){action('snapshot');await sleep(120);const logs=run(['logcat','-d','--pid='+pid,'-v','raw','-s','UFGTest:I']);const m=require('./phone_snapshot.js')(logs);states.push({label,...m});return m;}
async function expect(label,predicate){for(let i=0;i<40;i++){const m=await state(label);if(predicate(m)){console.log(label+': '+m.kind);return m;}await sleep(300);}throw Error('Transition timed out: '+label);}
async function tap(id){action('tap',id);await sleep(700);}
async function boot(){run(['shell','am','force-stop',pkg]);run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity']);await sleep(1800);pid=run(['shell','pidof',pkg]).trim();action('dismiss_intro');await expect('home',m=>m.kind==='home');}
async function drag(a,b){action('lineup_drag',a+' '+b);await sleep(1100);}
async function main(){
 await boot();await tap('settings');await expect('settings',m=>m.mobileSettings===true);await tap('local.primaryTeam');await tap('local.selectTeam|8');
 action('back');await expect('home-after-settings',m=>m.kind==='home');await tap('team');let m=await expect('selected-real-madrid',m=>m.kind==='squad'&&m.clubID===8&&m.roster.length>11);screen('01_my_team');
 await tap('local.bench');
 let starter=m.roster.find(p=>p.slot===1),bench=m.roster.find(p=>p.slot===11);await drag(bench.id,starter.id);
 m=await expect('saved-pre-match-lineup',m=>m.roster.some(p=>p.id===bench.id&&p.slot===1));screen('02_saved_lineup');
 await boot();await tap('team');m=await expect('persisted-team-and-lineup',m=>m.kind==='squad'&&m.clubID===8&&m.roster.some(p=>p.id===bench.id&&p.slot===1));
 action('back');await expect('home-after-team',m=>m.kind==='home');await tap('quick');await expect('quick',m=>m.kind==='teams');screen('03_quick_ready');
 // The start target exists immediately when the saved club skips initial selection.
 await tap('start');m=await expect('playing-saved-team',m=>m.kind==='playing'&&m.homeName==='RMA');screen('04_banner');await sleep(2200);
 action('gesture_pass');await sleep(1200);action('gesture_pass_left');await sleep(500);screen('05_blue_pass_charge');await sleep(1800);
 action('pause');await expect('pause',m=>m.kind==='pause');screen('06_pause');await tap('match_squad');
 m=await expect('live-squad',m=>m.kind==='lineup'&&m.liveLineup&&m.roster.some(p=>p.id===bench.id&&p.slot===1));await tap('local.bench');screen('07_live_squad');
 let originalOut,originalIn;
 for(let count=1;count<=5;count++){
  starter=m.roster.find(p=>p.active&&!p.role.includes('GK'));
  bench=m.roster.find(p=>p.slot>=11&&!p.blocked&&!p.role.includes('GK'));
  if(!starter||!bench)throw Error('Not enough eligible substitutes');
  if(count===1){originalOut=starter.id;originalIn=bench.id;}
  await drag(bench.id,starter.id);
  m=await expect('substitution-'+count,m=>m.substitutions===count&&m.roster.some(p=>p.id===bench.id&&p.active));
  if(m.roster.filter(p=>p.active).length!==11)throw Error('Active player count changed');
  if(count===1){
   action('lineup_swap',originalOut+' '+originalIn);await sleep(700);m=await state('retired-player-rejected');
   if(m.substitutions!==1||m.roster.some(p=>p.id===originalOut&&p.active))throw Error('Retired player re-entered');
  }
 }
 screen('08_five_substitutions');fs.writeFileSync(path.join(out,'memory-after-substitutions.txt'),run(['shell','dumpsys','meminfo',pkg]));
 bench=m.roster.find(p=>p.slot>=11&&!p.blocked);starter=m.roster.find(p=>p.active&&!p.role.includes('GK'));
 action('lineup_swap',bench.id+' '+starter.id);await sleep(800);m=await state('sixth-substitution-rejected');if(m.substitutions!==5||!m.notice)throw Error('Substitution limit failed');
 action('back');await expect('pause-after-squad',m=>m.kind==='pause');await tap('item:button_resume');await expect('resumed',m=>m.kind==='playing');await sleep(2000);screen('09_player_ring_and_name');
 const profile=cp.spawn(process.execPath,[path.join(__dirname,'profile_match.js'),'v7_advanced_after_subs','25'],{stdio:'inherit'});await new Promise((resolve,reject)=>{profile.on('error',reject);profile.on('exit',code=>code?reject(Error('Profile failed')):resolve());});
 action('test_finish');await expect('result',m=>m.kind==='result');screen('10_result');await tap('item:button_gameover_ok');await expect('home-end',m=>m.kind==='home');
 fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));fs.writeFileSync(path.join(out,'input.log'),run(['logcat','-d','--pid='+pid,'-v','brief','-s','UFGInput:I','UFGPhoneTest:I','UFGRenderBudget:I','AndroidRuntime:E']));
 console.log('PASS: saved main club, persistent pre-match drag, applied starting lineup, live drag substitutions, 11 active players, retired/limit guards, resume, player marker and real result.');
}
main().catch(e=>{fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));console.error(e);process.exitCode=1});
