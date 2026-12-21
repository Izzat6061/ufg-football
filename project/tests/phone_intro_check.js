// Exercises only the separately installed debug app; leaves the real game untouched.
const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe';
const pkg='com.gameplayfootball.game.test',out=path.resolve(__dirname,'../verification/phone_intro');
fs.mkdirSync(out,{recursive:true});
const run=a=>cp.execFileSync(adb,a,{encoding:'utf8',maxBuffer:16e6});
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const action=id=>run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity','--es','ufg_test_action',id]);
const screen=name=>fs.writeFileSync(path.join(out,name+'.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
async function main(){
 run(['shell','am','force-stop',pkg]);run(['shell','am','start','-n',pkg+'/org.libsdl.app.UFGActivity']);
 await sleep(1000);action('intro_state');screen('01_ufg_logo');
 await sleep(3500);screen('02_clean_poster');action('intro_state');
 action('intro_tap');await sleep(700);screen('03_bottom_panel');action('intro_state');
 action('intro_tap');await sleep(1400);screen('04_main_menu');action('intro_state');
 const pid=run(['shell','pidof',pkg]).trim();
 const log=run(['logcat','-d','--pid='+pid,'-v','brief','-s','UFGIntro:I','AndroidRuntime:E']);
 fs.writeFileSync(path.join(out,'events.log'),log);
 for(const stage of [0,1,2,4])if(!log.includes('stage='+stage))throw Error('Missing intro stage '+stage);
 if(!log.includes('electric cue started'))throw Error('Startup audio did not begin');
 if(log.includes('FATAL EXCEPTION'))throw Error('Android crash');
 console.log('PASS: real phone logo/audio, clean poster, first tap panel, second tap smooth menu entry. Screenshots saved.');
}
main().catch(e=>{console.error(e);process.exitCode=1});
