"""Draws every look again and builds all the files in looks/.   python make_all.py
Needs Python 3 with Pillow and numpy, and Chrome."""
import subprocess,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
for f in ('screens','more','modes','menus'): subprocess.run([sys.executable,f+'.py'],cwd=HERE/'source',check=True)
sys.path.insert(0,str(HERE)); import build_looks
jobs=[subprocess.Popen([sys.executable,str(HERE/'build_looks.py'),l['file']]) for l in build_looks.LOOKS if not l.get('spare')]
if any([j.wait() for j in jobs]): sys.exit('A look could not be built. See the message above.')
subprocess.run([sys.executable,'empty_places.py'],cwd=HERE/'source',check=True)   # the grid's picture without tiles
subprocess.run([sys.executable,str(HERE/'make_overview.py')],check=True)
subprocess.run([sys.executable,str(HERE/'menu_preview.py')],check=True)
