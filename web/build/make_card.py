#!/usr/bin/env python3
"""Packs the folder card/ for the web page: one .js file for each file on the card, so that the
page also works when it is opened from a folder, without a server. Big ones load when they are used."""
import base64, gzip, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
CARD, OUT = os.path.join(HERE, '..', '..', 'card'), os.path.join(HERE, '..', 'card')
os.makedirs(OUT, exist_ok=True)
index = []
for folder, inside, files in os.walk(CARD):
    inside.sort()
    for f in sorted(files):
        path = os.path.relpath(os.path.join(folder, f), CARD).replace(os.sep, '/')
        ext = path.rsplit('.', 1)[-1].upper()
        if ext in ('MD', 'TXT', 'BIN'):
            continue
        data = open(os.path.join(folder, f), 'rb').read()
        size = len(data)
        if ext == 'APP':
            data = data[:2048]          # the code in it is for the phone: here only name and picture count
        packed = base64.b64encode(gzip.compress(data, 9, mtime=0)).decode()
        entry = {'path': path.upper(), 'size': len(data)}
        if len(packed) < 6000:
            entry['data'] = packed
        else:
            entry['js'] = path.upper().replace('/', '-').replace('.', '-') + '.js'
            with open(os.path.join(OUT, entry['js']), 'w') as o:
                o.write('KIRA_FILE("%s","%s");\n' % (path.upper(), packed))
        index.append(entry)
order = ['TOWN', 'DUSK', 'NEON', 'SAKURA', 'ZELLIGE']   # looks as they come in Settings
index.sort(key=lambda e: order.index(e['path'][-12:-4].split('/')[-1]) if e['path'].endswith('.LKS') else -1)
with open(os.path.join(OUT, 'index.js'), 'w') as o:
    o.write('/* Made by build/make_card.py from card/. */\nwindow.KIRA_CARD = ' + json.dumps(index, separators=(',', ':')) + ';\n')
print(len(index), 'files,', sum(os.path.getsize(os.path.join(OUT, f)) for f in os.listdir(OUT)) // 1024, 'KB')
