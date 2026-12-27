import sys,http.server,os,re
class H(http.server.SimpleHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(s,*a): pass
    def do_GET(s):
        p=s.translate_path(s.path); 
        if not os.path.isfile(p): s.send_error(404); return
        d=open(p,'rb').read(); r=re.match(r'bytes=(\d+)-(\d*)',s.headers.get('Range') or ''); n=len(d)
        if r: a=int(r[1]); b=min(n-1,int(r[2]) if r[2] else n-1); d=d[a:b+1]; s.send_response(206); s.send_header('Content-Range','bytes %d-%d/%d'%(a,b,n))
        else: s.send_response(200)
        s.send_header('Accept-Ranges','bytes'); s.send_header('Content-Type',{'m3u8':'application/vnd.apple.mpegurl','ts':'video/mp2t','m4s':'video/mp4'}.get(p.split('.')[-1]) or s.guess_type(p)); s.send_header('Content-Length',str(len(d))); s.end_headers()
        try: s.wfile.write(d)
        except OSError: pass
os.chdir(sys.argv[2]); S=type('S',(http.server.ThreadingHTTPServer,),{'handle_error':lambda *a:None})
S(('127.0.0.1',int(sys.argv[1])),H).serve_forever()
