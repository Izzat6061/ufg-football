// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Offline audio preparation: licensed recordings, not generated stock noises.
const fs=require('fs'),path=require('path'),cp=require('child_process'),crypto=require('crypto');
const [input,assets,ffmpeg]=process.argv.slice(2);if(!ffmpeg)throw Error('sourceFolder assetsRoot ffmpegExecutable required');
const out=path.join(assets,'media/sounds');const notices=[];
const hash=f=>crypto.createHash('sha256').update(fs.readFileSync(f)).digest('hex');
function convert(source,file,start,duration,filter){
 const args=['-y','-hide_banner','-loglevel','error','-ss',String(start),'-i',source,'-t',String(duration),'-af',filter,'-ar','44100','-ac','1','-c:a','pcm_s16le',path.join(out,file)];
 cp.execFileSync(ffmpeg,args);return hash(path.join(out,file));
}
const kicks=path.join(input,'kicks_1044.wav'),whistle=path.join(input,'whistles_1105.wav');
for(const [i,start]of [.28,2.38,5.18,7.92,10.66].entries()){
 const file=i?'kick_0'+(i+1)+'.wav':'ballsound.wav';
 const digest=convert(kicks,file,start,.44,'highpass=f=80,lowpass=f=10000,volume=3dB,alimiter=limit=0.89:level=0,afade=t=in:d=0.002,afade=t=out:st=0.40:d=0.04');
 notices.push({file:'media/sounds/'+file,title:'Ball Kicked',author:'Joseph SARDIN',source:'https://bigsoundbank.com/ball-kicked-s1044.html',download:'https://bigsoundbank.com/UPLOAD/bwf-en/1044.wav',licence:'CC0-1.0',licenceURL:'https://creativecommons.org/publicdomain/zero/1.0/',sourceSHA256:hash(kicks),sha256:digest,changes:'Separate kick '+(i+1)+' cropped at '+start+' s for 0.44 s; filtered, gain-limited, faded, mono 44100 Hz 16-bit PCM.'});
}
for(const [file,start,length]of [['whistle2.wav',5.55,.72],['whistle3.wav',3.55,1.16]]){
 const digest=convert(whistle,file,start,length,'highpass=f=500,lowpass=f=11000,volume=-4dB,alimiter=limit=0.85:level=0,afade=t=in:d=0.008,afade=t=out:st='+(length-.05)+':d=0.05');
 notices.push({file:'media/sounds/'+file,title:'Whistle, plastic #2',author:'Joseph SARDIN',source:'https://bigsoundbank.com/whistle-plastic-2-s1105.html',download:'https://bigsoundbank.com/UPLOAD/bwf-en/1105.wav',licence:'CC0-1.0',licenceURL:'https://creativecommons.org/publicdomain/zero/1.0/',sourceSHA256:hash(whistle),sha256:digest,changes:'Cropped '+start+'..'+(start+length)+' s; filtered, gain-limited, faded, mono 44100 Hz 16-bit PCM.'});
}
const crowdFiles=fs.readdirSync(path.join(input,'crowd_gregor'),{recursive:true}).filter(f=>f.endsWith('.mp3'));
for(const [file,number,lufs,duration]of [['crowd01.wav','10',-24,28],['crowd02.wav','01',-20,28]]){
 const relative=crowdFiles.find(f=>f.includes(' - '+number+' - '));if(!relative)throw Error('Crowd source missing '+number);
 const source=path.join(input,'crowd_gregor',relative);
 const graph='[0:a]atrim=duration='+duration+',asetpts=PTS-STARTPTS,asplit=3[a][b][c];[a]atrim=start=1:end='+(duration-1)+',asetpts=PTS-STARTPTS[body];[b]atrim=start='+(duration-1)+':end='+duration+',asetpts=PTS-STARTPTS,afade=t=out:d=1[tail];[c]atrim=end=1,asetpts=PTS-STARTPTS,afade=t=in:d=1[head];[tail][head]amix=inputs=2:duration=shortest:normalize=0[join];[body][join]concat=n=2:v=0:a=1,highpass=f=75,lowpass=f=10000,loudnorm=I='+lufs+':TP=-3:LRA=8[aout]';
 cp.execFileSync(ffmpeg,['-y','-hide_banner','-loglevel','error','-i',source,'-filter_complex',graph,'-map','[aout]','-ar','44100','-ac','1','-c:a','pcm_s16le',path.join(out,file)]);
 notices.push({file:'media/sounds/'+file,title:'Free Crowd Cheering Sounds — '+path.basename(relative),author:'Gregor Quendel',source:'https://opengameart.org/content/free-crowd-cheering-sounds',authorURL:'https://www.gregorquendel.com/',licence:'CC-BY-4.0',licenceURL:'https://creativecommons.org/licenses/by/4.0/',sourceSHA256:hash(source),sha256:hash(path.join(out,file)),changes:'First 28 s cropped; 1 s tail-to-head crossfade for a 27 s seamless loop; EQ, loudness normalization, mono 44100 Hz 16-bit PCM. No endorsement implied.'});
}
const metadata=path.join(assets,'licenses');fs.mkdirSync(metadata,{recursive:true});fs.writeFileSync(path.join(metadata,'audio_sources.json'),JSON.stringify(notices,null,2));
console.log('Prepared five distinct real kicks, two whistle cues and two independently recorded 27-second crowd layers; source/derived hashes and credits recorded.');
