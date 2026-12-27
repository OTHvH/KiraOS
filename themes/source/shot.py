"""Turns an HTML page into a PNG with Chrome. Set CHROME to its path if it isn't found."""
import os,re,shutil,subprocess
from pathlib import Path
def chrome():
    for c in (os.environ.get('CHROME'),shutil.which('google-chrome'),shutil.which('chromium'),shutil.which('chrome'),r'C:\Program Files\Google\Chrome\Application\chrome.exe',r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'):
        if c and Path(c).exists(): return c
    raise SystemExit('Chrome was not found. Set the variable CHROME to its path.')
def shot(name,html,w,h):
    """The picture, and beside it <name>-plain.png: the same without any text, for the back screen,
    and <name>-lock.png: "Phone locked" in place of the welcome, for the locked phone."""
    if name in ('people','modes','more','render'):
        k=html.replace('Welcome back, ','Phone ').replace('Welcome back','Phone').replace('WELCOME BACK','PHONE').replace('KIRA','LOCKED')
        k=re.sub(r'(<b [^>]*>)Kira<',r'\1locked<',k).replace('>Kira<','>Locked<')
        # a longer word: smaller where it would touch the picture
        k=k.replace('font:700 48px/48px Reem Kufi','font:700 37px/48px Reem Kufi').replace('font:38px/46px Anton;letter-spacing:1px','font:30px/42px Anton;letter-spacing:1px')
        one(name+'-lock',k,w,h)
        t=re.sub(r'<div[^>]*>Press OK</div>','',html)
        one(name+'-plain',t+'<style>*{color:transparent!important;text-shadow:none!important;-webkit-text-stroke:0!important}</style>',w,h)
    return one(name,html,w,h)
def one(name,html,w,h):
    work=Path('work'); work.mkdir(exist_ok=True); page=Path(name+'.html'); page.write_text(html,encoding='utf-8')
    png=(work/(name+'.png')).resolve()
    subprocess.run([chrome(),'--headless=new','--no-sandbox','--disable-gpu','--allow-file-access-from-files','--hide-scrollbars','--force-device-scale-factor=1','--default-background-color=00000000',f'--window-size={w},{h}',f'--screenshot={png}','--virtual-time-budget=3000',page.resolve().as_uri()],stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
    page.unlink(); return png
