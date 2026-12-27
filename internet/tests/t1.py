from t_pan import *
p=Phone(NOKIA,PAGES,v=2)
w=run('all well',p,[PC,Phone.MAC],[3000,'snap:a1',wait_page,'snap:a2',new,'2',wait_page,'snap:a3','DOWN',300,'snap:a4','DOWN','DOWN','UP',new,'3',wait_page,'snap:a5',new,'BACK'])
