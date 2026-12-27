import struct,ctypes
from PIL import Image
L=ctypes.CDLL('/tmp/sn/test/film.so'); f=open('/tmp/sn/test/stream.bin','rb').read(); i=0;n=0
while i<len(f):
    k=struct.unpack_from('<I',f,i)[0]; b=f[i+4:i+4+k]; i+=4+k; n+=1
    d=chr(b[0]) ; x=struct.unpack_from('<4H',b,1) if d in'RH' else (b[1],b[2]|b[3]<<8,b[4]) if d=='J' else bytes(b[1:40])
    print(n,d,k,x)
