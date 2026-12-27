# walk.py: from the menu snapshot, open app (page,row,col) and press keys; several runs in parallel
import subprocess,sys
jobs=[]
SN=lambda n: n.split('@')[1]+'.snap' if '@' in n else 'menu.snap'
for a in sys.argv[1:]:
    name,keys=a.split('=',1); jobs.append((name,subprocess.Popen(['timeout','112','python3','keys.py',SN(name),'w_%s.png'%name.split('@')[0]]+keys.split(),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)))
for n,j in jobs:
    o=j.communicate()[0].decode(); print(n,[l for l in o.splitlines() if 'poll' not in l][:4] and [l[:260] for l in o.splitlines() if 'poll' not in l][:4])
