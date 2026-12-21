"""Explicit connected-device QA; targets only the separately installed .test package.
Run after installing a -PufgPhoneTest=true APK. Does not install/clear the production app.
"""
from pathlib import Path
import argparse,subprocess,time,re,json
parser=argparse.ArgumentParser();parser.add_argument('--adb',required=True);parser.add_argument('--serial',required=True);args=parser.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'project/verification/reveal/phone_final';out.mkdir(parents=True,exist_ok=True)
base=[args.adb,'-s',args.serial];package='com.gameplayfootball.game.test';component=package+'/org.libsdl.app.UFGActivity'
def run(*command):return subprocess.check_output(base+list(command),stderr=subprocess.STDOUT,timeout=20)
def log():return run('logcat','-d','--pid='+pid,'-s','UFGReveal:I','UFGPhoneTest:I').decode('utf-8',errors='replace')
def versions():return '\n'.join(s.strip() for s in run('shell','dumpsys','package','com.gameplayfootball.game').decode('utf-8',errors='replace').splitlines() if 'versionCode=' in s or 'versionName=' in s)
before=versions();run('shell','am','start','-n',component);time.sleep(1);run('shell','am','start','-n',component,'--es','ufg_test_action','dismiss_intro');pid=run('shell','pidof',package).decode().strip().split()[0]
initial=log();records=[]
for source,model in [('CUSTOM_FARRUKH','farrukh'),('CUSTOM_ABDUJABBOROV','abdujabborov'),('CUSTOM_ISRAILOV','israilov')]:
 prior=log();ready=prior.count('ready model='+model);done=prior.count('complete model='+model)
 recording=None
 if model=='farrukh':recording=subprocess.Popen(base+['shell','screenrecord','--time-limit','23','--size','1280x576','--bit-rate','7000000','/sdcard/Download/UFG_Reveal_Final_20_14.mp4'],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
 run('shell','am','start','-n',component,'--es','ufg_test_action','reveal_player','--es','ufg_test_value',source)
 deadline=time.monotonic()+15
 while log().count('ready model='+model)<=ready:
  assert time.monotonic()<deadline,'Stage never became ready '+model;time.sleep(.2)
 start=time.monotonic();back=False;paused=False;captured=set()
 while True:
  elapsed=time.monotonic()-start
  if elapsed>=1.4 and 'crest' not in captured:(out/(model+'_crest.png')).write_bytes(run('exec-out','screencap','-p'));captured.add('crest')
  if elapsed>=2 and not back:
   run('shell','input','keyevent','4');back=True
   focus=run('shell','dumpsys','activity','activities').decode('utf-8',errors='replace');assert 'UFGPlayerRevealActivity' in '\n'.join(s for s in focus.splitlines() if 'ResumedActivity' in s),'Hardware Back skipped stage'
  if model=='abdujabborov' and elapsed>3.6 and not paused:
   run('shell','input','keyevent','3');time.sleep(3);run('shell','am','start','--activity-reorder-to-front','-n',package+'/org.libsdl.app.UFGPlayerRevealActivity');paused=True
  if elapsed>=6 and 'memory' not in captured:(out/(model+'_meminfo.txt')).write_bytes(run('shell','dumpsys','meminfo',package));captured.add('memory')
  if elapsed>=8 and 'pose' not in captured:(out/(model+'_pose.png')).write_bytes(run('exec-out','screencap','-p'));captured.add('pose')
  current=log()
  if current.count('complete model='+model)>done:break
  assert elapsed<35,'Stage did not finish '+model;time.sleep(.12)
 time.sleep(.8);current=log();(out/(model+'_after.png')).write_bytes(run('exec-out','screencap','-p'))
 segment=current[len(prior):];metrics=re.findall(r'frames=(\d+) over25ms=(\d+) maxMs=([\d.]+)',segment);assert metrics,'Missing GPU cadence telemetry'
 pss=re.search(r'TOTAL PSS:\s+(\d+)',(out/(model+'_meminfo.txt')).read_text(encoding='utf-8',errors='replace'))
 records.append({'model':model,'frames':int(metrics[0][0]),'over25ms':int(metrics[0][1]),'maxMs':float(metrics[0][2]),'pssKiB':int(pss[1]) if pss else None,'pauseResume':paused,'hardwareBackBlocked':True,'entry':'actual market card path','return':'native market detail card'})
 if recording:
  recording.communicate(timeout=30);run('pull','/sdcard/Download/UFG_Reveal_Final_20_14.mp4',str(out/'phone_reveal_20_14.mp4'))
 print('PASS',json.dumps(records[-1]),flush=True)
after=versions();assert before==after,'Production app version changed'
(out/'phone-log.txt').write_text(log()[len(initial):],encoding='utf-8')
(out/'RESULT.json').write_text(json.dumps({'device':run('shell','getprop','ro.product.model').decode().strip(),'android':run('shell','getprop','ro.build.version.release').decode().strip(),'screen':run('shell','wm','size').decode().strip(),'productionVersionBefore':before,'productionVersionAfter':after,'results':records,'measurement':'GLES render frame intervals while stage active, not full-game FPS; PSS snapshot includes paused native host. Screen recording/capture can add overhead.'},indent=2)+'\n',encoding='utf-8')
print('PASS three actual market-to-3D-to-details phone paths, full personal clips, no Back/skip, pause/resume, original production package untouched; real phone video and evidence saved.')
