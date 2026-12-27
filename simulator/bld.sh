cd /tmp/v6; sh sys/build.sh 2>&1 | grep -i "error\|too\|__end"; sh start/build.sh | tail -4; CARD=/tmp/new/APPS SYMS=/tmp/new/sy sh build.sh 2>&1 | grep -i "error\|undefined\|too big"
d=/tmp/sdc8/APPS; mkdir -p $d/PHOTOS; cp /tmp/new/APPS/*.APP $d/; cp /tmp/new/APPS/PHOTOS/ENHANCE.BIN $d/PHOTOS/; ls -la /tmp/new/APPS/{PHOTOS,PIN,HOME}.APP /tmp/new/APPS/PHOTOS
