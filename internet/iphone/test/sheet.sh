python3 - "$@" <<'P'
import sys
from PIL import Image
l=sys.argv[1:]; c=7; im=Image.new('RGB',(244*c,330*((len(l)+c-1)//c)))
for i,f in enumerate(l): im.paste(Image.open('/tmp/sn/shots/'+f+'.png').convert('RGB').resize((240,320)),(244*(i%c),330*(i//c)))
im.save('/tmp/r.png')
P
