import http.server,time,sys,os
os.chdir('/tmp/bt/web/site'); from urllib.parse import unquote
class H(http.server.SimpleHTTPRequestHandler):
    def translate_path(s,p): p=super().translate_path(p); return p.replace('nk-whatsapp-test',os.environ.get('WAPAGE','nk-whatsapp-test'))
    def do_GET(s):
        if '/report' in s.path: open('/tmp/sn/report.txt','a').write(unquote(s.path[8:])+'\n')
        time.sleep(float(sys.argv[1]) if s.path.endswith('.html') else .05); super().do_GET()
    def log_message(s,*a): pass
http.server.ThreadingHTTPServer(('127.0.0.1',8099),H).serve_forever()
