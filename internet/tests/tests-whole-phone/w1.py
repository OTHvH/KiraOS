from t_web import *
do('the phone calls',[U(1),1500,'snap:on','OK',500,lambda s:s.phone.prog.quit(s.phone) or True],v=1)
