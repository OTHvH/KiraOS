// Keeps advertising away: what comes from a server on the list is not loaded. The PC program does it with a rule for the whole
// browser; here each page stops it by itself. The list is the one of the PC (ads.txt), as sorted numbers made from the names.
(function () {
    if (window.nkAds || /(^|\.)whatsapp\.(com|net)$/.test(location.hostname)) return;
    Object.defineProperty(window, 'nkAds', { value: 1 });
    var list = null, known = {};
    function load() { var t = atob('@ADS@'), b = new Uint8Array(t.length), i; for (i = 0; i < t.length; i++) b[i] = t.charCodeAt(i); list = new Uint32Array(b.buffer); }
    function there(n) { var h = 2166136261, i, a = 0, z, k; for (i = 0; i < n.length; i++) h = Math.imul(h ^ n.charCodeAt(i), 16777619); h >>>= 0; z = list.length; while (a < z) { k = a + z >> 1; if (list[k] < h) a = k + 1; else z = k; } return list[a] === h; }
    function bad(u) {
        if (!u) return false; var h, p, r; u = String(u);
        if (!/^\s*(https?:|wss?:)?\/\//i.test(u)) return false;
        try { h = new URL(u, location.href).hostname.toLowerCase(); } catch (x) { return false; }
        if (h in known) return known[h]; if (h == location.hostname) return false; if (!list) load();
        for (p = h, r = false; p.indexOf('.') > 0 && !r; p = p.slice(p.indexOf('.') + 1)) r = there(p);
        return known[h] = r;
    }
    function failed(e) { setTimeout(function () { e.dispatchEvent(new Event('error')); }, 0); }
    // what the page itself asks for
    var get = window.fetch, open = XMLHttpRequest.prototype.open, send = XMLHttpRequest.prototype.send, beacon = navigator.sendBeacon;
    window.fetch = function (u) { return bad(u && u.url || u) ? Promise.reject(new TypeError('Load failed')) : get.apply(this, arguments); };
    XMLHttpRequest.prototype.open = function (m, u) { this.nkBad = bad(u); return open.apply(this, arguments); };
    XMLHttpRequest.prototype.send = function () { if (this.nkBad) { failed(this); return; } return send.apply(this, arguments); };
    if (beacon) navigator.sendBeacon = function (u) { return bad(u) ? true : beacon.apply(navigator, arguments); };
    // what it puts into itself
    var EMPTY = 'data:text/javascript,';
    function clean(e) {
        var t = e.tagName, u = t && e.getAttribute && e.getAttribute('src'); if (!u || !bad(u)) return;
        if (t == 'SCRIPT') { e.type = 'text/blocked'; e.removeAttribute('src'); e.remove(); failed(e); }
        else if (t == 'IFRAME') { e.setAttribute('src', 'about:blank'); e.style.setProperty('display', 'none', 'important'); }
        else if (t == 'IMG' || t == 'VIDEO') e.removeAttribute('src');
    }
    [['HTMLScriptElement', EMPTY], ['HTMLIFrameElement', 'about:blank'], ['HTMLImageElement', '']].forEach(function (k) {
        var P = window[k[0]].prototype, d = Object.getOwnPropertyDescriptor(P, 'src'); if (!d || !d.set) return;
        Object.defineProperty(P, 'src', { configurable: true, enumerable: true, get: d.get, set: function (u) { if (bad(u)) { failed(this); if (k[1]) d.set.call(this, k[1]); if (k[0] == 'HTMLIFrameElement') this.style.setProperty('display', 'none', 'important'); } else d.set.call(this, u); } });
        P.setAttribute = function (n, u) { if (/^src$/i.test(n) && bad(u)) { this.src = u; return; } return Element.prototype.setAttribute.apply(this, arguments); };
    });
    new MutationObserver(function (l) { l.forEach(function (m) { [].forEach.call(m.addedNodes, function (e) { if (e.nodeType != 1) return; clean(e); if (e.firstElementChild) [].forEach.call(e.querySelectorAll('script[src],iframe[src],img[src]'), clean); }); }); }).observe(document, { childList: true, subtree: true });
})();
