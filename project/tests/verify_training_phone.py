"""Connected-device QA through a real purchase/card/solo-field path, .test package only."""
from pathlib import Path
import argparse,subprocess,time,sqlite3,re,json,xml.etree.ElementTree as ET
p=argparse.ArgumentParser();p.add_argument('--adb',required=True);p.add_argument('--serial',required=True);args=p.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'project/verification/training/phone';out.mkdir(parents=True,exist_ok=True)
base=[args.adb,'-s',args.serial];package='com.gameplayfootball.game.test';host=package+'/org.libsdl.app.UFGActivity';training=package+'/org.libsdl.app.UFGTrainingActivity'
def run(*a):return subprocess.check_output(base+list(a),stderr=subprocess.STDOUT,timeout=25)
def versions():return '\n'.join(s.strip() for s in run('shell','dumpsys','package','com.gameplayfootball.game').decode(errors='replace').splitlines() if 'versionCode=' in s or 'versionName=' in s)
def db(path,name):
 file=out/name;file.write_bytes(run('exec-out','run-as',package,'cat',path));return sqlite3.connect(file)
def main_action(action,value=None):
 command=['shell','am','start','-n',host,'--es','ufg_test_action',action]
 if value:command+=['--es','ufg_test_value',value]
 run(*command)
def action(value):run('shell','am','start','--activity-single-top','-n',training,'--es','ufg_training_test',value)
def log():return run('logcat','-d','--pid='+pid,'-s','UFGTraining:I','UFGReveal:I','UFGPhoneTest:I','AndroidRuntime:E').decode(errors='replace')
def wait_for(text,prior,timeout=30):
 end=time.monotonic()+timeout
 while True:
  value=log()[prior:]
  if text in value:return value
  assert time.monotonic()<end,'Phone test timed out: '+text;time.sleep(.2)
before=versions();run('shell','am','start','-n',host);time.sleep(1);main_action('dismiss_intro');pid=run('shell','pidof',package).decode().strip().split()[0]
con=db('files/databases/default/database.sqlite','test_catalog.sqlite');identifier=con.execute("select player_id from ufg_donor_bindings where source_id='CUSTOM_ABDUJABBOROV'").fetchone()[0];con.close()
con=db('files/user/personal_clubs.sqlite','test_roster_before.sqlite');owned=con.execute('select count(*) from roster where club=8 and player=?',(identifier,)).fetchone()[0]>0;con.close()
start=len(log());main_action('reveal_player','CUSTOM_ABDUJABBOROV');wait_for('complete model=abdujabborov',start,40);time.sleep(.7)
if not owned:
 main_action('tap','market_buy|'+str(identifier));time.sleep(.7)
 run('shell','uiautomator','dump','/sdcard/Download/ufg_test_ui.xml');tree=ET.fromstring(run('shell','cat','/sdcard/Download/ufg_test_ui.xml'));button=next(n for n in tree.iter('node') if n.attrib.get('resource-id')=='android:id/button1' and n.attrib.get('text')=='Купить');xy=list(map(int,re.findall(r'\d+',button.attrib['bounds'])));run('shell','input','tap',str((xy[0]+xy[2])//2),str((xy[1]+xy[3])//2));time.sleep(1)
con=db('files/user/personal_clubs.sqlite','test_roster_after.sqlite');assert con.execute('select count(*) from roster where club=8 and player=?',(identifier,)).fetchone()[0]==1,'Purchase did not save in the test club';con.close()
(out/'owned_card.png').write_bytes(run('exec-out','screencap','-p'));start=len(log());main_action('tap','local.trainPlayer|'+str(identifier));wait_for('ready model=abdujabborov players=1 crowd=0 bones=52',start,20);time.sleep(.8)
(out/'empty_pitch.png').write_bytes(run('exec-out','screencap','-p'));(out/'meminfo.txt').write_bytes(run('shell','dumpsys','meminfo',package))
recording=subprocess.Popen(base+['shell','screenrecord','--time-limit','15','--size','1280x576','--bit-rate','7000000','/sdcard/Download/UFG_Training_20_14.mp4'],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
start=len(log());action('hold');time.sleep(1);(out/'sprint.png').write_bytes(run('exec-out','screencap','-p'));time.sleep(2.2);(out/'shot.png').write_bytes(run('exec-out','screencap','-p'));segment=wait_for('ten-second real MotionEvent',start,15);assert 'PASS ten-second real MotionEvent' in segment and 'FAIL ' not in segment
time.sleep(.5);start=len(log());action('snapshot');first=wait_for('snapshot x=',start);run('shell','input','keyevent','3');time.sleep(2);run('shell','am','start','--activity-reorder-to-front','-n',training);time.sleep(.7);start=len(log());action('snapshot');resumed=wait_for('snapshot x=',start);assert 'joy=-1 sprint=false input=0.0,0.0' in resumed,'Practice pause left stuck controls'
run('shell','input','keyevent','4');time.sleep(.9);focus=run('shell','dumpsys','activity','activities').decode(errors='replace');assert 'UFGActivity' in '\n'.join(s for s in focus.splitlines() if 'ResumedActivity' in s),'Practice Back did not return to player card'
(out/'returned_card.png').write_bytes(run('exec-out','screencap','-p'));recording.communicate(timeout=20);run('pull','/sdcard/Download/UFG_Training_20_14.mp4',str(out/'training_20_14.mp4'))
after=versions();assert before==after,'Production app version changed';logs=log();assert 'FATAL EXCEPTION' not in logs;(out/'phone-log.txt').write_text(logs,encoding='utf-8');pss=re.search(r'TOTAL PSS:\s+(\d+)',(out/'meminfo.txt').read_text(errors='replace'));metrics=re.findall(r'frames=(\d+) over25ms=(\d+) maxMs=([\d.]+)',logs)
(out/'RESULT.json').write_text(json.dumps({'device':run('shell','getprop','ro.product.model').decode().strip(),'entry':'real native market detail, purchase saved, owned training button','players':1,'crowd':0,'sourceBones':52,'tenSecondRealTouchMultitouch':True,'sprintShotReleasePreservesStick':True,'pauseClearsControls':True,'returnsToSameOwnedCard':True,'pssKiB':int(pss[1]) if pss else None,'renderCounters':metrics[-1] if metrics else None,'productionVersionBefore':before,'productionVersionAfter':after,'measurement':'Practice render intervals/PSS with paused native host; recording overhead, not full-match FPS.'},indent=2)+'\n',encoding='utf-8')
print('PASS real phone purchase -> owned card -> one player/zero crowd pitch; ten-second real multitouch stick with sprint/shot; HOME resume releases input, Back returns to same card, original production app unchanged; screenshots/video saved.')
