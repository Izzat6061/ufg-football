// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const donor=process.argv[2],assets=process.argv[3];if(!assets||!donor)throw Error('Usage: DONOR_ROOT ASSETS_ROOT');
const text=fs.readFileSync(path.join(donor,'Assets/Scripts/CareerManager.cs'),'utf8');
const market=text.slice(text.indexOf('public List<PlayerCardData> PopulateTransferMarket()'),text.indexOf('// Display catalogue'));
const re=/CreatePlayer\("([^"]+)",\s*"([^"]+)",\s*(\d+),\s*PlayerPosition\.(\w+),\s*([\d,\s]+)\)/g;
const avatarFor=name=>{const n=name.toLowerCase();if(n.includes('izzat.j'))return'izzat_j';if(n.includes('izzatjon'))return'izzatjon';if(n.includes('abduholiq'))return'abduholiqov';for(const key of ['ronaldo','messi','mbappe','carvajal','bellingham','mendy','courtois','militao','rudiger','tchouameni','valverde'])if(n.includes(key))return key;if(n.includes('vini'))return'vini';return'';};
const modelFor=name=>{const n=name.toLowerCase();if(n.includes('izzat.j'))return'vratar';if(n.includes('izzatjon'))return'izzat';if(n.includes('abduholiq'))return'sunnat';for(const key of ['ronaldo','messi','mbappe','carvajal','bellingham','courtois','rudiger','tchouameni','valverde'])if(n.includes(key))return key;if(n.includes('vini'))return'vini';return'hammaga';};
const players=[];
for(const m of market.matchAll(re)){const v=m[5].split(',').map(x=>Number(x.trim()));if(v.length!==11)throw Error('Donor player stat count');players.push({sourceID:m[1],name:m[2],age:+m[3],role:m[4],rating:v[0],stats:v.slice(1,10),price:v[10],model:modelFor(m[2]),avatar:avatarFor(m[2])});}
if(players.length!==12||new Set(players.map(p=>p.sourceID)).size!==12)throw Error('Expected exactly twelve canonical donor transfer cards');
// Expose the donor club's named model-bearing footballers as well. Without
// these cards Mbappe/Vini/Bellingham assets would be shipped but unreachable
// in the native game's older database. Preserve canonical free-agent IDs.
const club=text.match(/ucl\.clubs\.Add\(CreateClub\("RMA",[^\n]+/);
if(!club)throw Error('Donor Real Madrid roster missing');
const named=[...club[0].matchAll(/"([^"]+)",\s*(\d+)/g)].slice(1);
if(named.length!==11)throw Error('Expected donor eleven');
const clubSlots=[['GK',28,62,60,70,55,30,85,75,84,0,45000000],['RB',26,84,83,79,80,68,81,88,79,10,38000000],['CB',27,79,78,75,72,50,0,84,88,10,48000000],['CB',26,81,80,74,73,52,0,83,86,10,42000000],['LB',25,86,85,78,81,65,80,87,78,10,36000000],['DMF',26,76,75,84,82,72,0,90,85,10,52000000],['CMF',25,82,81,86,85,78,79,91,82,10,55000000],['AMF',24,84,85,89,89,84,68,86,77,10,75000000],['RWF',24,89,90,83,88,84,55,83,74,10,68000000],['CF',25,89,90,80,86,92,45,87,88,10,110000000],['LWF',24,93,94,82,91,86,50,84,75,10,95000000]];
// CreateClub arguments are lwf,cf,rwf,amf,dmf,cmf,lb,cb1,cb2,rb,gk.
const order=[10,9,7,8,6,4,5,3,2,1,0];
for(let slot=0;slot<11;slot++){const p=named[order[slot]],name=p[1],rating=+p[2];if(players.some(c=>c.name===name))continue;
 const v=clubSlots[slot],stats=v.slice(2,11);if(slot===0)stats[8]=rating;if(slot===2||slot===3||slot===5)stats[5]=rating;
 players.push({sourceID:'RMA_'+String(slot+1).padStart(2,'0'),name,age:v[1],role:v[0],rating,stats,price:v[11],model:modelFor(name),avatar:avatarFor(name),source:'CreateClub RMA starting11'});
}
if(players.length!==22)throw Error('Expected twelve market + ten distinct donor club cards');
const out=path.join(assets,'media/donor');fs.mkdirSync(out,{recursive:true});fs.mkdirSync(path.join(assets,'media/avatars'),{recursive:true});
const names=['izzat_j','izzatjon','abduholiqov','ronaldo','messi','mbappe','carvajal','bellingham','mendy','courtois','militao','rudiger','tchouameni','valverde','vini'];
const provenance=[];for(const name of names){const file=path.join(donor,'Assets/Resources/avatars',name+'.png');const bytes=fs.readFileSync(file);fs.writeFileSync(path.join(assets,'media/avatars',name+'.png'),bytes);provenance.push({name,sha256:crypto.createHash('sha256').update(bytes).digest('hex')});}
fs.writeFileSync(path.join(out,'players.tsv'),players.map(p=>[p.sourceID,p.name,p.age,p.role,p.rating,...p.stats,p.price,p.model,p.avatar?'media/avatars/'+p.avatar+'.png':''].join('\t')).join('\n')+'\n');
fs.writeFileSync(path.join(out,'catalog.json'),JSON.stringify({schema:1,source:'Assets/Scripts/CareerManager.cs PopulateTransferMarket/CreateRonaldo/CreateClub RMA',players,avatars:provenance},null,2));
console.log('PASS: '+players.length+' stable donor cards and '+provenance.length+' byte-identical canonical avatars');
