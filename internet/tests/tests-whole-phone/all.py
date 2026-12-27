import sys; sys.path[:0]=['/tmp/pylib','/tmp/b','/tmp/bt/win']; import webdir
import subprocess,re,sys
from concurrent.futures import ThreadPoolExecutor
T=sys.argv[1:] or re.findall(r"^ '(.*?)':lambda",open('/tmp/bt/win/w2.py').read(),re.M)
def r(n): return subprocess.run(['timeout','150','python3','w2.py',n],capture_output=True,text=True,cwd='/tmp/bt/win')
with ThreadPoolExecutor(4) as x:
    for n,o in zip(T,x.map(r,T)): print(o.stdout[-1800:].rstrip(),o.stderr[-300:] if o.returncode else '')
