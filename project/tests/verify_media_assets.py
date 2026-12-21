"""20.13 source provenance, full source animation channels and portrait/model identity."""
from pathlib import Path
from collections import Counter
import hashlib,json,struct,subprocess
from PIL import Image
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets'
sha=lambda b:hashlib.sha256(b).hexdigest()
spec=json.loads((root/'project/data/media_players_20_13.json').read_text(encoding='utf-8'))['players']
models=json.loads((root/'project/data/media_models_20_13.json').read_text(encoding='utf-8'))
manifest=json.loads((assets/'media/objects/players/donor/manifest.json').read_text(encoding='utf-8'))['records']
rows={t[0]:t for t in [s.split('\t') for s in (assets/'media/donor/players.tsv').read_text(encoding='utf-8').splitlines()]}
catalog=json.loads((assets/'media/donor/catalog.json').read_text(encoding='utf-8')) if (assets/'media/donor/catalog.json').exists() else None
for p in spec:
 key=p['model'];record=next(r for r in manifest if r['name']==key);source=(root/models[key]['file']).read_bytes()
 assert sha(source)==record['sha256'],key
 extracted=json.loads((assets/f'media/animations/celebration/{key}/{key}.animation.json').read_text(encoding='utf-8'))
 imported=json.loads((assets/f'media/animations/celebration/{key}/IMPORT.json').read_text(encoding='utf-8'))
 assert extracted['source_sha256']==sha(source)==imported['source_sha256']
 length,typ=struct.unpack_from('<II',source,12);gltf=json.loads(source[20:20+length]);animation=gltf['animations'][0]
 assert len(animation['channels'])==len(extracted['channels'])==imported['source_channels']
 assert round(extracted['duration_seconds']*1000)==imported['duration_ms']
 assert imported['target_bones']==13 and imported['meshes_copied']==0 and imported['textures_copied']==0
 assert all(ch['times']==sorted(ch['times']) and len(ch['times'])>1 for ch in extracted['channels'])
 t=rows[p['sourceID']];assert (t[3],int(t[4]),t[15],t[16],t[17])==(p['role'],p['rating'],key,p['avatar'],'UBOY')
 image=Image.open(assets/p['avatar']).convert('RGBA');alpha=image.getchannel('A');hist=alpha.histogram();assert hist[0]>image.width*image.height*.12 and sum(hist[240:])>image.width*image.height*.2
 # A torso reaches the lower edge, instead of the original isolated floating head.
 last=alpha.crop((0,image.height*9//10,image.width,image.height));assert sum(last.histogram()[128:])>last.width*last.height*.25
 assert record['retarget']['attachmentErrorMax']<1e-6 and record['retarget']['upperPaletteUsesModelPivots']
 assert any(m.get('clubAtlas') and '_clubkit_' in m['path'] for m in record['materials'])
 for material in record['materials']:assert (assets/material['path']).is_file()
assert (assets/'media/avatars/abdujabborov_20_13.png').read_bytes()==(root/'history/user_media_20_13/unwanted_kit_reference.png').read_bytes()
policy=json.loads((root/'project/data/portrait_policy_20_12.json').read_text(encoding='utf-8'))
assert len([p for p in (assets/'media/avatars').rglob('*') if p.is_file()])==316
for source,entry in json.loads((root/'project/data/star_portraits_20_13.json').read_text()).items():
 assert rows[source][16]==entry['path'] and sha((assets/entry['path']).read_bytes())==entry['sha256']
baseline=json.loads((root/'project/tests/reference_media_20_13.json').read_text())['files']
for relative in policy['customPortraits'].values():
 assert sha((assets/relative).read_bytes())==baseline['project/app/src/main/assets/'+relative]
kit=assets/'databases/default/images_teams/ufg26/UBOY_kit_01.png';assert kit.read_bytes()==kit.with_name('UBOY_kit_02.png').read_bytes()
assert Image.open(kit).width==Image.open(kit).height
print('PASS original GLB SHA-256, three model/club/role/rating bindings, full 53/53/40 source channels, original clip durations, 13-bone runtime provenance, three true-alpha shoulder portraits, 316 retained portraits including original custom and two star exceptions, matching club kit atlases.')
