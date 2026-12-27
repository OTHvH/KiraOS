s=open('/tmp/b/ks4.py').read()
s=s.replace("p.mu.ctl_flush_tb()\n","p.hook(0x103bad94,lambda q:q.mu.mem_read(q.r(4)+9,1)[0]==0 and print('light',q.r(0),round(q.us/1e6,2),flush=True))\np.mu.ctl_flush_tb()\n",1).replace("print('   L'","None and print('   L'").replace("print('   ret'","(lambda *a,**k:0)('   ret'").replace("print('  E24'","(lambda *a,**k:0)('  E24'")
exec(compile(s,'x','exec'))
