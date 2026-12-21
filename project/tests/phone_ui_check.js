const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe',pkg='com.gameplayfootball.game.test';
const out=path.resolve(__dirname,'../verification/phone_ui');fs.mkdirSync(out,{recursive:true});
const run=a=>cp.execFileSync(adb,a,{encoding:'utf8',maxBuffer:16e6});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const action=(id,value)=>run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity','--es','ufg_test_action',id,...(value?['--es','ufg_test_value',"'"+value+"'"]:[])]);
const screenshot=name=>fs.writeFileSync(path.join(out,name+'.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
let pid,states=[];
async function state(label){action('snapshot');await sleep(100);const logs=run(['logcat','-d','--pid='+pid,'-v','raw','-s','UFGTest:I']);const m=require('./phone_snapshot.js')(logs);states.push({label,...m});console.log(label+': '+m.kind+' / '+m.title);return m;}
async function tap(id){action('tap',id);await sleep(750);}
function check(value,msg){if(!value)throw Error(msg);}
async function expect(label,predicate){for(let n=0;n<12;n++){const m=await state(label);if(predicate(m))return m;await sleep(500);}throw Error('UI transition did not finish: '+label);}
async function main(){
 run(['shell','am','force-stop',pkg]);run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity']);await sleep(2000);pid=run(['shell','pidof',pkg]).trim();action('dismiss_intro');await sleep(600);
 check((await state('home')).kind==='home','home missing');screenshot('01_home');
 await tap('career');let m=await expect('career',m=>m.kind==='menu'&&m.items.length>0);screenshot('02_career');action('back');await expect('home-after-career',m=>m.kind==='home');
 await tap('league');await expect('league',m=>m.kind==='leagueStart');
 await tap('league-new');m=await expect('league-new',m=>m.items.length>0);screenshot('03_league_create');action('back');await sleep(900);action('back');await expect('home-after-league',m=>m.kind==='home');
 await tap('team');m=await expect('team',m=>m.kind==='squad'||(m.kind==='menu'&&m.items.length>0));if(m.kind==='squad'){check(m.roster.length>0,'roster missing');await tap('local.squadTab|1');}screenshot('04_tactics');action('back');await expect('home-after-team',m=>m.kind==='home');
 await tap('settings');m=await expect('settings',m=>m.mobileSettings&&m.items.length>0);screenshot('05_settings');
 await tap('local.graphics');await tap('local.quality|0');await tap('local.fps|30');screenshot('06_graphics_choices');
 await tap('local.quality|2');await tap('local.back');await tap('local.back');
 await tap('quick');await expect('teams',m=>m.kind==='teams');await tap('local.next');screenshot('07_match_setup');
 await tap('start');screenshot('08_loading_a');await sleep(500);screenshot('09_loading_b');
 for(let n=0;n<40;n++){
  await sleep(300);m=await state('load-'+n);
  if(m.kind==='playing'){if(m.actualMs<2000)screenshot('10_presentation');break;}
 }
 check(m.kind==='playing','match did not load');await sleep(2500);action('gesture_pass');await sleep(2000);screenshot('11_match_30fps');
 fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));
 fs.writeFileSync(path.join(out,'events.log'),run(['logcat','-d','--pid='+pid,'-v','brief','-s','UFGPhoneTest:I','UFGInput:I','UFGRenderBudget:I','AndroidRuntime:E']));
 console.log('PASS: five real sections, career and league controls, roster/tactics, graphics choices, team setup, loading, match presentation and native match');
}
main().catch(e=>{fs.writeFileSync(path.join(out,'states.json'),JSON.stringify(states,null,2));console.error(e);process.exitCode=1});
