# the folder APPS/WEB gets places of its own on the pretend card, so that a saved phone still finds the rest
import fatimg
old=fatimg.Card.folder
def folder(s,p):
    if not p.endswith('/WEB'): return old(s,p)
    k=s.next[0]; s.next[0]=60000; c=old(s,p); s.next[0]=k; return c
fatimg.Card.folder=folder
