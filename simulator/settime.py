b=bytearray(open('/tmp/v6/out/START.BIN','rb').read()); i=b.index(b'NKPCTIM\0'); b[i+8:i+14]=bytes([26,12,31,23,59,30]); open('/tmp/v6/out/START.BIN','wb').write(b)
