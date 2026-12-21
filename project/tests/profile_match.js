// Records the separate debug test package only. Does not change phone settings.
const fs=require('fs'),cp=require('child_process'),path=require('path');
const adb=process.env.LOCALAPPDATA+'/Android/Sdk/platform-tools/adb.exe';
const label=process.argv[2],seconds=Number(process.argv[3]||30);
if(!/^[a-z0-9_-]+$/i.test(label||''))throw Error('profile label required');
const out=path.resolve(__dirname,'../verification',label);fs.mkdirSync(out,{recursive:true});
const command=(args)=>cp.execFileSync(adb,args,{encoding:'utf8',maxBuffer:16e6});
const pkg='com.gameplayfootball.game.test',pid=command(['shell','pidof',pkg]).trim();
if(!/^\d+$/.test(pid))throw Error('test game is not running');
const layers=command(['shell','dumpsys','SurfaceFlinger','--list']);fs.writeFileSync(path.join(out,'layers.txt'),layers);
const layer=layers.split('\n').find(s=>s.includes(pkg)&&s.includes('SurfaceView')&&s.includes('(BLAST)'))?.trim();
if(!layer)throw Error('test SurfaceView BLAST layer missing');
fs.writeFileSync(path.join(out,'battery-start.txt'),command(['shell','dumpsys','battery']));
fs.writeFileSync(path.join(out,'memory-start.txt'),command(['shell','dumpsys','meminfo',pkg]));
const logger=cp.spawn(adb,['logcat','--pid='+pid,'-v','brief','-T','1','-s','UFGPerf:I','UFGInput:I','UFGTest:I','AndroidRuntime:E']);
let log='';logger.stdout.on('data',b=>log+=b);logger.stderr.on('data',b=>log+=b);
const stamps=new Set(),raw=[];const started=Date.now();
async function run(){
 while(Date.now()-started<seconds*1000){
  const text=command(['shell','dumpsys','SurfaceFlinger','--latency',"'"+layer+"'"]);raw.push(text);
  for(const row of text.split('\n')){const m=row.trim().match(/^\d+\s+(\d+)\s+\d+$/);if(m&&Number(m[1])>0&&Number(m[1])<9e18)stamps.add(m[1]);}
  await new Promise(r=>setTimeout(r,800));
 }
 logger.kill();fs.writeFileSync(path.join(out,'native.log'),log);fs.writeFileSync(path.join(out,'surface-raw.txt'),raw.join('\n---sample---\n'));
 const ts=[...stamps].map(Number).sort((a,b)=>a-b),intervals=ts.slice(1).map((n,i)=>(n-ts[i])/1e6),sorted=[...intervals].sort((a,b)=>a-b);
 // Drop the first two native reports because their accumulator may precede this capture.
 const native=log.split('\n').filter(s=>s.includes('UFGPerf')).map(s=>{try{return JSON.parse(s.slice(s.indexOf('{')))}catch{return null}}).filter(Boolean).slice(2);
 const summary={label,phone:'Redmi Note 10 Pro M2101K6P',package:pkg,seconds:(Date.now()-started)/1000,source:'SurfaceFlinger BLAST actual presentation timestamps',frames:ts.length};
 if(ts.length>2)Object.assign(summary,{fps:(ts.length-1)*1e9/(ts.at(-1)-ts[0]),p50Ms:sorted[Math.floor(sorted.length*.5)],p95Ms:sorted[Math.floor(sorted.length*.95)],p99Ms:sorted[Math.floor(sorted.length*.99)],over50ms:intervals.filter(s=>s>50).length});
 summary.nativeWindows=native.length;summary.stages={};
 for(const stage of ['skin','mesh','upload','draw_submit','present_wait','audio','gpu','tick']){
  if(!native.every(n=>n[stage]))continue;
  const ms=native.reduce((v,n)=>v+n[stage].ms,0),calls=native.reduce((v,n)=>v+n[stage].calls,0);
  summary.stages[stage]={ms,calls,averageMs:calls?ms/calls:null};
 }
 if(summary.stages.tick)summary.simulationHz=summary.stages.tick.calls/native.reduce((sum,n)=>sum+n.seconds,0);
 fs.writeFileSync(path.join(out,'summary.json'),JSON.stringify(summary,null,2));
 fs.writeFileSync(path.join(out,'memory-end.txt'),command(['shell','dumpsys','meminfo',pkg]));
 fs.writeFileSync(path.join(out,'battery-end.txt'),command(['shell','dumpsys','battery']));
 fs.writeFileSync(path.join(out,'screenshot.png'),cp.execFileSync(adb,['exec-out','screencap','-p'],{maxBuffer:16e6}));
 console.log(JSON.stringify(summary,null,2));
}
run().catch(e=>{logger.kill();console.error(e);process.exitCode=1});
