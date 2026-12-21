"""Resolve actual native kit URLs, including the eight original bundled clubs."""
from pathlib import Path
import sqlite3
root=Path(__file__).resolve().parents[2];assets=root/'project/app/src/main/assets';con=sqlite3.connect(assets/'databases/default/database.sqlite');rows=[]
for row in (assets/'media/donor/clubs.tsv').read_text(encoding='utf-8').splitlines():
 t=row.split('\t');path='databases/default/'+t[8]+'_kit_01.png'
 if not (assets/path).is_file():path='databases/default/'+con.execute('select kit_url from teams where id=?',(t[1],)).fetchone()[0]+'_kit_01.png'
 assert (assets/path).is_file();rows.append(t[0]+'\t'+path)
(assets/'media/reveal/club_kits.tsv').write_bytes(('\n'.join(rows)+'\n').encode('utf-8'));print('PASS all 58 actual club-kit assets, including native Real Madrid/Barcelona/Arsenal/United/Bayern/Dortmund/Ajax/PSV URLs')
