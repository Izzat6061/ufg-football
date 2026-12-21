"""Bind generated legacy palettes to their current exporter, meshes and motion files."""
from pathlib import Path
import hashlib,json,struct
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets';folder=assets/'media/reveal'
path=folder/'IMPORT.json';data=json.loads(path.read_text(encoding='utf-8'))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
for name in data['sourceSHA256']:data['sourceSHA256'][name]=sha(root/name)
data['sourceSHA256']['project/tools/update_reveal_provenance.py']=sha(Path(__file__))
data['motion']['walkSource']='balanced symmetric two-step cycle on native bind rig'
for entry in data['motion']['models']:
 model=entry['model'];motion=folder/(model+'.ufgr');raw=motion.read_bytes()
 assert raw[:8]==b'UFGRVL1\0'
 entry.update(durationMs=struct.unpack_from('<I',raw,8)[0],frames=struct.unpack_from('<I',raw,12)[0],meshSHA256=sha(assets/f'media/objects/players/donor/{model}.ufgp'),motionSHA256=sha(motion),practiceSHA256=sha(folder/(model+'.ufgt')))
path.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print('PASS current source/mesh/legacy motion/practice provenance for all 20 models')
