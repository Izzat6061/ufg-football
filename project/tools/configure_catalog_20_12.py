"""User's 20.12 catalogue policy: twelve portrait clubs, custom agents and UI stats.

Run after import_market_2026.py; never edits source FC26 facts or saved games.
"""
from pathlib import Path
import hashlib,json

ROOT=Path(__file__).resolve().parents[2]
KEEP={'RMA','FCB','ARS','BAY','ATM','LIV','MCI','MUN','CHE','BVB','B04','PSG'}

def configure(assets=ROOT/'project/app/src/main/assets',facts_path=ROOT/'project/data/market_2026_facts.json'):
    donor=assets/'media/donor'
    catalog=json.loads((donor/'catalog.json').read_text(encoding='utf-8'))
    facts=json.loads(facts_path.read_text(encoding='utf-8'))
    by_id={p['id']:p for p in facts['players']}
    custom={'CUSTOM_IZZATJON':('Izzatjon','RW',80),
            'CUSTOM_ABDUKHOLIQOV':('Abduholiqov','CB',77),
            'CUSTOM_IZZAT_J':('Izzat','GK',79)}
    media_file=ROOT/'project/data/media_players_20_13.json'
    media=json.loads(media_file.read_text(encoding='utf-8'))['players'] if media_file.exists() else []
    extra={p['sourceID'] for p in media}
    star_file=ROOT/'project/data/star_portraits_20_13.json'
    stars=json.loads(star_file.read_text(encoding='utf-8')) if star_file.exists() else {}
    keep_paths={p['avatar'] for p in media};stat_rows=[]
    for p in catalog['players']:
        if p['sourceID'] in custom:
            p['name'],p['role'],rating=custom[p['sourceID']]
            if p['rating']!=rating:
                ratio=rating/p['rating']
                for key in ('stats','profile'):p[key]=[max(1,min(99,round(v*ratio))) for v in p[key]]
            p['rating']=rating;p['club']='';p['ratingSource']='UFG'
        if p['sourceID'] in stars:p['avatar']=stars[p['sourceID']]['path']
        if p['club'] not in KEEP and p['sourceID'] not in custom and p['sourceID'] not in extra and p['sourceID'] not in stars:p['avatar']=''
        if p['avatar']:keep_paths.add(p['avatar'])
        r=by_id.get(p['eaID'],{}).get('fc26')
        if r:
            keys=['gkDiving','gkHandling','gkKicking','gkReflexes','def','gkPositioning'] if p['role']=='GK' else ['pac','sho','pas','dri','def','phy']
            values=[r['stats'].get(k,{}).get('value',0) for k in keys]
            assert all(1<=v<=99 for v in values),p['sourceID']
        elif p['sourceID'] in custom:
            s=p['stats'];values=([79,77,67,79,62,77] if p['role']=='GK' else [round((s[0]+s[1])/2),s[4],s[2],s[3],s[5],round((s[6]+s[7])/2)])
        else:values=[]
        p['cardStats']=values
        if values:stat_rows.append(p['sourceID']+'\t'+'\t'.join(map(str,values)))
    # Delete only validated regular portrait files inside this project's assets.
    avatar_root=(assets/'media/avatars').resolve();removed=[]
    for path in sorted(avatar_root.rglob('*')):
        if not path.is_file():continue
        assert path.resolve().is_relative_to(avatar_root)
        rel=path.relative_to(assets).as_posix()
        if rel not in keep_paths:
            removed.append({'path':rel,'bytes':path.stat().st_size,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
            path.unlink()
    policy=ROOT/'project/data/portrait_policy_20_12.json'
    prior=json.loads(policy.read_text(encoding='utf-8')) if policy.exists() else {}
    deleted={e['path']:e for e in prior.get('removed',[]) if e['path'] not in keep_paths};deleted.update({e['path']:e for e in removed})
    policy.write_text(json.dumps({'clubs':sorted(KEEP),'starPortraits':stars,'customPortraits':{p['sourceID']:p['avatar'] for p in catalog['players'] if p['sourceID'] in custom},'kept':sorted(keep_paths),'removed':list(deleted.values()),'removedBytes':sum(e['bytes'] for e in deleted.values())},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for path in keep_paths:assert (assets/path).is_file(),path
    (donor/'players.tsv').write_text('\n'.join('\t'.join([p['sourceID'],p['name'],str(p['age']),p['role'],str(p['rating'])]+list(map(str,p['stats']))+[str(p['price']),p['model'],p['avatar'],p['club'],p['ratingSource'],str(p['eaID']),str(p['height']),str(p['weight']),p['alternates'],','.join(map(str,p['profile']))]) for p in catalog['players'])+'\n',encoding='utf-8')
    (donor/'card_stats.tsv').write_text('\n'.join(stat_rows)+'\n',encoding='utf-8')
    catalog['portraitClubs']=sorted(KEEP)
    (donor/'catalog.json').write_text(json.dumps(catalog,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    provenance=assets/'licenses/market_2026_sources.json'
    source=json.loads(provenance.read_text(encoding='utf-8'));source['images']=[e for e in source['images'] if (assets/e['path']).is_file()]
    provenance.write_text(json.dumps(source,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    if media:
        from configure_media_20_13 import apply
        apply(assets)
    print('PASS 20.12 portrait policy:',len(keep_paths),'retained,',len(deleted),'removed,',round(sum(e['bytes'] for e in deleted.values())/1024**2,2),'MiB removed; three corrected custom agents; factual six-stat cards.')

if __name__=='__main__':configure()
