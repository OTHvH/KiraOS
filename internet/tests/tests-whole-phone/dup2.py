import re
src=open('/tmp/bt/win/dup.py').read()
src=src.replace("play(); p" ,"play(); p").replace("(rec if c=='r' else play)(); p.press('up',2)","TR.clear(); on[0]=c==os.environ.get('W','p'); (rec if c=='r' else play)(); p.press('up',2); on[0]=0")
src=src.replace("order=os","on=[0]; TR=[]\ncur=lambda:p.m32(0xf008c1bc)\nimport collections\ndef blk(mu,a,n,_):\n    if on[0]: TR.append(a)\np.mu.hook_add(UC_HOOK_BLOCK,blk)\norder=os")
exec(src)
import pickle; pickle.dump(TR,open('/tmp/bt/win/tr_%s.pkl'%order,'wb')); print(len(TR))
