# One web view of the real WebKit, as Scripting has it: scripts at the document's start, messages with answers, loadHTML at about:blank
import gi,sys,json,threading,io,base64,time
gi.require_version('Gtk','3.0'); gi.require_version('WebKit2','4.1')
from gi.repository import Gtk,WebKit2,GLib,Gdk
import cairo
ua=sys.argv[1] if len(sys.argv)>1 else ''
um=WebKit2.UserContentManager(); st=WebKit2.Settings(); st.set_enable_developer_extras(True); st.set_property('hardware-acceleration-policy',WebKit2.HardwareAccelerationPolicy.NEVER); st.set_enable_write_console_messages_to_stdout(False)
try: st.set_property('media-playback-requires-user-gesture',False)
except Exception: pass
if ua: st.set_user_agent(ua)
v=WebKit2.WebView(user_content_manager=um,settings=st,website_policies=WebKit2.WebsitePolicies(autoplay=WebKit2.AutoplayPolicy.ALLOW)) 
w=Gtk.Window(type=Gtk.WindowType.POPUP); w.set_default_size(300,340); v.set_size_request(300,340); w.add(v); w.show_all()
def out(o): sys.stdout.write(json.dumps(o)+'\n'); sys.stdout.flush()
pend={}; n=[0]
def msg(m,val,reply,name):
    n[0]+=1; pend[n[0]]=(val.get_context(),reply); reply.ref() if hasattr(reply,'ref') and False else None; out({'msg':name,'body':json.loads(val.to_json(0) or 'null'),'n':n[0]}); return True
def ready(v,ev):
    out({'load':ev.value_nick,'uri':v.get_uri()})
v.connect('load-changed',ready); v.connect('load-failed',lambda v,e,u,err:(out({'fail':u,'why':err.message}),False)[1])
v.connect('script-dialog',lambda *a:True)
def do(c):
    k=c['do']; i=c.get('i')
    if k=='script': um.add_script(WebKit2.UserScript.new(c['s'],WebKit2.UserContentInjectedFrames.ALL_FRAMES,WebKit2.UserScriptInjectionTime.START,None,None))
    elif k=='handler': um.connect('script-message-with-reply-received::'+c['s'],msg,c['s']); um.register_script_message_handler_with_reply(c['s'],None)
    elif k=='url': v.load_uri(c['s'])
    elif k=='html': v.load_html(c['s'],None)
    elif k=='reload': v.reload()
    elif k=='back': v.go_back()
    elif k=='forward': v.go_forward()
    elif k=='can': out({'i':i,'r':v.can_go_back()})
    elif k=='size': v.set_size_request(c['w'],c['h']); w.resize(c['w'],c['h'])
    elif k=='reply':
        ctx,r=pend.pop(c['n']); from gi.repository import JavaScriptCore; r.return_value(JavaScriptCore.Value.new_from_json(ctx,json.dumps(c['r'])))
    elif k=='js':
        def done(v,res,_):
            try: x=v.call_async_javascript_function_finish(res); out({'i':i,'r':json.loads(x.to_json(0) or 'null')})
            except Exception as e: out({'i':i,'e':str(e)})
        v.call_async_javascript_function(c['s'],-1,None,None,None,None,done,None)
    elif k=='shot':
        def done(v,res,_):
            try:
                s=v.get_snapshot_finish(res); a=cairo.ImageSurface(cairo.FORMAT_RGB24,c['w'],round(c['w']*s.get_height()/s.get_width())); g=cairo.Context(a); f=c['w']/s.get_width(); g.scale(f,f); g.set_source_surface(s); g.paint(); b=io.BytesIO(); a.write_to_png(b); out({'i':i,'r':base64.b64encode(b.getvalue()).decode()})
            except Exception as e: out({'i':i,'e':str(e)})
        v.get_snapshot(WebKit2.SnapshotRegion.VISIBLE,WebKit2.SnapshotOptions.NONE,None,done,None)
    return False
def safe(c):
    try: do(c)
    except Exception as e: sys.stderr.write(repr(e)+'\n'); c.get('i') and out({'i':c['i'],'e':str(e)})
    return False
def read():
    for l in sys.stdin: GLib.idle_add(safe,json.loads(l))
    GLib.idle_add(Gtk.main_quit)
threading.Thread(target=read,daemon=True).start(); Gtk.main()
