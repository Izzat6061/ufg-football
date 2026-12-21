"""Idempotently add the three user-defined Unwanted Boys identities to the catalogue.
UFG_MODIFIED_NOTICE: 2026.20.13, 2026-10-18. Existing identities are retained.
"""
from pathlib import Path
import json

ROOT=Path(__file__).resolve().parents[2]

def apply(assets=ROOT/'project/app/src/main/assets'):
    donor=assets/'media/donor'
    spec=json.loads((ROOT/'project/data/media_players_20_13.json').read_text(encoding='utf-8'))
    catalog=json.loads((donor/'catalog.json').read_text(encoding='utf-8'))
    new={p['sourceID']:p for p in spec['players']}
    players=[p for p in catalog['players'] if p['sourceID'] not in new]+list(new.values())
    assert len(players)==1660 and len({p['sourceID'] for p in players})==1660
    catalog['players']=players
    catalog['counts']['players']=len(players);catalog['counts']['customUFG']=6
    for club in catalog['clubs']:
        if club['code']=='UBOY':club['primary']=[30,28,29];club['secondary']=[85,66,61]
    (donor/'catalog.json').write_text(json.dumps(catalog,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    rows=[]
    for p in players:
        assert not p['avatar'] or (assets/p['avatar']).is_file(),p['avatar']
        rows.append([p['sourceID'],p['name'],str(p['age']),p['role'],str(p['rating'])]+list(map(str,p['stats']))+[str(p['price']),p['model'],p['avatar'],p['club'],p['ratingSource'],str(p['eaID']),str(p['height']),str(p['weight']),p['alternates'],','.join(map(str,p['profile']))])
    (donor/'players.tsv').write_text('\n'.join('\t'.join(r) for r in rows)+'\n',encoding='utf-8')
    stats=[p['sourceID']+'\t'+'\t'.join(map(str,p.get('cardStats',[]))) for p in players if p.get('cardStats')]
    (donor/'card_stats.tsv').write_text('\n'.join(stats)+'\n',encoding='utf-8')
    roster=[line.split('\t') for line in (donor/'club_players.tsv').read_text(encoding='utf-8').splitlines() if not line.startswith('UBOY\t')]
    for slot,p in enumerate(new.values()):roster.append(['UBOY',str(slot),p['sourceID'],p['name'],'DM' if p['role']=='CDM' else 'LM',str(p['age']),str(p['rating'])])
    assert len(roster)==1657 and len({r[2] for r in roster})==1657
    (donor/'club_players.tsv').write_text('\n'.join('\t'.join(r) for r in roster)+'\n',encoding='utf-8')
    clubs=[line.split('\t') for line in (donor/'clubs.tsv').read_text(encoding='utf-8').splitlines()]
    for c in clubs:
        if c[0]=='UBOY':c[5]='30,28,29';c[6]='85,66,61';c[12]='0'
    (donor/'clubs.tsv').write_text('\n'.join('\t'.join(c) for c in clubs)+'\n',encoding='utf-8')
    metadata=json.loads((donor/'clubs.json').read_text(encoding='utf-8'));metadata['market2026']['players']=1660;metadata['market2026']['unwantedPlayers']=3
    for club in metadata['market2026']['clubs']:
        if club['code']=='UBOY':club['primary']=[30,28,29];club['secondary']=[85,66,61]
    (donor/'clubs.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS three stable Unwanted Boys identities, user ratings/positions, 1660 players / 1657 club members; club remains a three-player catalogue entry without fabricated teammates.')

if __name__=='__main__':apply()
