// WhatsApp Web on a narrow screen: one thing at a time, like the app on a phone. The page is made for a
// wide window with the list and the chat side by side. This only moves and hides its own columns.
// How the columns are named was learned from "WAllie - REsponsive" by Ilamparithi M (MIT licence),
// github.com/ilamparithi-in/WAllie-REsponsive
(function () {
    if (location.host != 'web.whatsapp.com' && location.pathname != '/nk-whatsapp-test.html') return;
    var root, left = false, view = '', timer = 0;
    function q(s, e) { return (e || document).querySelector(s); }
    function set(e, k, v) { if (e && e.getAttribute(k) != v) e.setAttribute(k, v); }
    var css = `
html[data-nk],html[data-nk] body,html[data-nk] #app,html[data-nk] #app>div,html[data-nk] [data-testid="wa-web-main-screen"]{min-width:0!important;--xlodrgm:0px!important;overflow:hidden!important}
html[data-nk] [data-nkc="box"]{min-width:0!important;width:100%!important;max-width:none!important;overflow:hidden!important;position:relative!important}
html[data-nk="list"] [data-nkc="box"],html[data-nk="left"] [data-nkc="box"]{height:calc(100% - 50px)!important}
html[data-nk] [data-nkc="list"],html[data-nk] [data-nkc="chat"],html[data-nk] [data-nkc="right"],html[data-nk] [data-testid="drawer-left"],html[data-nk] [data-testid="drawer-middle"]{
 position:absolute!important;left:0!important;right:auto!important;top:0!important;margin:0!important;width:100%!important;min-width:100%!important;max-width:100%!important;height:100%!important;flex:0 0 100%!important;
 transform:none!important;visibility:hidden!important;pointer-events:none!important;z-index:200!important}
html[data-nk] [data-nkc="over"]{position:absolute!important;left:0!important;top:0!important;width:100%!important;height:100%!important;pointer-events:none!important;z-index:300!important}
html[data-nk="list"] [data-nkc="list"],html[data-nk="chat"] [data-nkc="chat"],html[data-nk="right"] [data-nkc="right"],html[data-nk="left"] [data-testid="drawer-left"],html[data-nk="chat"][data-nkmiddle="1"] [data-testid="drawer-middle"]{
 visibility:visible!important;pointer-events:auto!important}
html[data-nk] [data-testid="drawer-left"]>*,html[data-nk] [data-testid="drawer-middle"]>*,html[data-nk] [data-testid="drawer-right"]>*,html[data-nk] [data-testid="drawer-right"],html[data-nk] #main,html[data-nk] #side{width:100%!important;min-width:0!important;max-width:100%!important}
html[data-nk] [data-nkc="rail"]{display:none!important}
html[data-nk="list"] [data-nkc="rail"],html[data-nk="left"] [data-nkc="rail"]{display:flex!important;position:fixed!important;left:0!important;right:0!important;bottom:0!important;top:auto!important;width:100%!important;min-width:0!important;max-width:none!important;
 height:50px!important;min-height:0!important;flex:none!important;padding:0 4px!important;box-sizing:border-box!important;align-items:center!important;z-index:500!important;border-top:1px solid rgba(134,150,160,.25)!important}
html[data-nk] [data-nkc="rail"]>div{display:flex!important;flex-direction:row!important;align-items:center!important;justify-content:space-evenly!important;width:100%!important;height:100%!important;padding:0!important;overflow:hidden!important}
html[data-nk] [data-testid="navbar-primary-section"],html[data-nk] [data-testid="navbar-primary-section"]>div,html[data-nk] [data-testid="navbar-footer-section"],html[data-nk] [data-testid="navbar-footer-section"]>div{display:contents!important}
html[data-nk] [data-nkc="rail"] hr,html[data-nk] [data-testid="navbar-primary-section"]>div>div:empty{display:none!important}
html[data-nk] [data-testid="drawer-fullscreen"]{left:0!important;width:100%!important;max-width:100%!important}
html[data-nk] [data-animate-modal-backdrop="true"],html[data-nk] [data-animate-modal-backdrop="true"]>div,html[data-nk] [data-animate-modal-popup="true"],html[data-nk] [data-animate-modal-body="true"],html[data-nk] [data-testid="popup-contents"],html[data-nk] [role="dialog"]{min-width:0!important;max-width:100vw!important;box-sizing:border-box!important}
html[data-nk] [data-testid="expressions-panel"]{width:100%!important;max-width:100vw!important}
html[data-nk] [data-nkc] *,html[data-nk] [data-nkc]{transition-duration:0s!important;transition-delay:0s!important}`;

    function columns() {
        var side = q('#side') || q('#pane-side'); if (!side) return null;
        var box = q('[data-testid="wa-web-main-screen"]>div');
        if (!box || !box.contains(side)) box = side.closest('.two,.three');
        if (!box) return null;
        var c = { box: box }, seen = false;
        [].forEach.call(box.children, function (e) {
            if (e.tagName == 'HEADER') c.rail = e;
            else if (e.contains(side)) { c.list = e; seen = true; }
            else if (e.matches('[data-testid="drawer-right"]') || q('[data-testid="drawer-right"]', e)) c.right = e;
            else if (q('[data-testid="drawer-left"],[data-testid="drawer-middle"]', e)) c.over = e;
            else if (q('#main', e) || e.id == 'main' || seen && !c.chat && e.tagName == 'DIV') c.chat = e;
        });
        return c.list ? c : null;
    }
    // Panels that WhatsApp places beside something of the wide window can begin left of our screen.
    function fit() {
        var l = document.querySelectorAll('[data-testid="expressions-panel"],[data-testid*="emoji"],[role="tabpanel"],#main input,footer input'), i, e, r, p;
        for (i = 0; i < l.length; i++) {
            for (e = null, p = l[i]; p && p.id != 'main' && p.id != 'app' && !p.hasAttribute('data-nkc'); p = p.parentElement) {
                r = p.getBoundingClientRect(); if (r.width > 40 && r.height > 20 && r.left < -2) e = p;
            }
            if (!e) continue;
            r = e.getBoundingClientRect(); var old = parseFloat(e.getAttribute('data-nkx')) || 0;
            e.setAttribute('data-nkx', old - r.left); e.style.setProperty('translate', (old - r.left) + 'px 0', 'important'); e.style.setProperty('max-width', '100vw', 'important');
        }
    }
    function update() {
        timer = 0; root = document.documentElement;
        var c = innerWidth > 700 ? null : columns(), v = '';
        if (c) {
            for (var k in c) set(c[k], 'data-nkc', k);
            var main = q('#main'), mid = q('[data-testid="drawer-middle"]'), l = q('[data-testid="drawer-left"]'), m = !!(mid && q('header', mid));
            if (!main && !m) left = false;
            set(root, 'data-nkmiddle', m ? '1' : '0');
            v = c.right && q('header', c.right) && !left ? 'right' : (main || m) && !left ? 'chat' : l && q('header', l) ? 'left' : 'list';
            if (!q('#nkStyle')) { var s = document.createElement('style'); s.id = 'nkStyle'; s.textContent = css; document.head.append(s); }
        }
        if (v == 'chat') { fit(); setTimeout(fit, 300); }
        if (v == view && (v ? root.getAttribute('data-nk') == v : true)) return;
        view = v; if (v) root.setAttribute('data-nk', v); else root.removeAttribute('data-nk');
        if (c) c.box.scrollLeft = 0;
        // reading first: writing begins with the phone's left key
        var a = document.activeElement; if (v == 'chat' && a && a.isContentEditable) a.blur();
        dispatchEvent(new Event('resize'));
    }
    function soon() { if (!timer) timer = setTimeout(update, 40); }
    function start() { new MutationObserver(soon).observe(document.body, { childList: true, subtree: true }); soon(); }
    if (document.body) start(); else addEventListener('DOMContentLoaded', start);
    addEventListener('resize', soon);
    // a chat that was left with Back is opened again from the list
    addEventListener('mousedown', function (e) { if (left && e.target.closest('[data-nkc="list"],[data-testid="drawer-left"]')) { left = false; soon(); } }, true);
    // links in messages open in the other tab, so that WhatsApp stays where it is
    addEventListener('click', function (e) {
        var a = e.target.closest && e.target.closest('a[href]');
        if (a && /^https?:/.test(a.href) && new URL(a.href).host != location.host && window.phoneGo) { e.preventDefault(); e.stopPropagation(); phoneGo(a.href); }
    }, true);
    function shown(s) { return [].some.call(document.querySelectorAll(s), function (e) { var r = e.getBoundingClientRect(); return r.width > 20 && r.height > 20 && getComputedStyle(e).visibility != 'hidden'; }); }
    window.nkView = function () { return view; };
    window.nkWrite = function () { var e = q('#main footer [contenteditable="true"]') || q('#main [contenteditable="true"][role="textbox"]'); if (e) e.focus(); return e ? '1' : '0'; };
    // the phone's Back key. 1 = done here, E = the page should get Escape, 0 = this is the list, leave
    window.nkBack = function () {
        update();
        if (shown('[data-animate-modal-popup="true"],[role="dialog"],[data-animate-media-viewer="true"],[data-testid="media-viewer-modal"],[data-menu-content="true"],[data-testid="expressions-panel"]')) return 'E';
        if (view == 'chat') { left = true; update(); return 'E'; }
        var e = view == 'right' ? q('[data-nkc="right"] header') : view == 'left' ? q('[data-testid="drawer-left"] header') : null;
        if (!e) return '0';
        var i = q('[data-testid="back"],[data-testid*="close"],[data-icon*="back"],[data-icon*="arrow-left"],[data-icon^="x"],[data-icon*="close"]', e);
        if (!i && view == 'left') i = q('[data-nkc="rail"] button'); if (!i) i = q('button,[role="button"]', e);
        if (i) (i.closest('button,[role="button"]') || i).click();
        soon(); return '1';
    };
})();
