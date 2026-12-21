// Android log entries are bounded; reconstruct the diagnostic snapshot chunks.
module.exports=function parseSnapshot(log){
 const lines=log.split('\n').map(s=>s.replace(/\r$/,'')).filter(s=>s.startsWith('snapshot state=')||s.startsWith('snapshot part='));
 if(!lines.length)throw Error('No diagnostic snapshot');
 const last=lines.at(-1);if(last.startsWith('snapshot state='))return JSON.parse(last.slice(15));
 let start=lines.length-1;while(start>=0&&!lines[start].startsWith('snapshot part=0/'))start--;
 if(start<0)throw Error('Incomplete diagnostic snapshot');
 const parts=lines.slice(start).map(s=>s.match(/^snapshot part=(\d+)\/(\d+) (.*)$/));
 if(parts.some((p,i)=>!p||Number(p[1])!==i||Number(p[2])!==parts.length))throw Error('Incomplete diagnostic snapshot');
 return JSON.parse(parts.map(p=>p[3]).join(''));
};
