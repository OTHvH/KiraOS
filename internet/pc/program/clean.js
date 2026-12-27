// Takes advertising out of pages. Most of it never arrives (see Ads.cs); this hides the empty places, skips
// what comes from the same place as a video itself, and stops see-through links that lie over a whole page.
(function () {
    var css = 'ins.adsbygoogle,[id^="google_ads"],[id^="div-gpt-ad"],[class*="ad-container"]:empty,iframe[src*="doubleclick.net"],iframe[src*="googlesyndication"],' +
        'ytd-ad-slot-renderer,ytm-promoted-video-renderer,ytm-promoted-sparkles-web-renderer,ytm-companion-slot,ad-slot-renderer,ytd-rich-item-renderer:has(ytd-ad-slot-renderer),' +
        'ytm-rich-item-renderer:has(ad-slot-renderer),#player-ads,.ytp-ad-overlay-container,#masthead-ad{display:none!important}';
    function style() { if (document.getElementById('nkClean') || !document.head) return; var s = document.createElement('style'); s.id = 'nkClean'; s.textContent = css; document.head.append(s); }
    function look() {
        style();
        if (!/(^|\.)youtube\.com$/.test(location.host)) return;
        var b = document.querySelector('.ytp-skip-ad-button,.ytp-ad-skip-button,.ytp-ad-skip-button-modern,.ytp-ad-skip-button-slot button'); if (b) b.click();
        var v = document.querySelector('.ad-showing video'); if (v && v.duration > 0.5 && isFinite(v.duration) && v.currentTime < v.duration - 0.3) v.currentTime = v.duration - 0.1;
    }
    setInterval(look, 300);
    // a page wants a file: the names of those that are ready on the PC. Only a real click on one counts.
    if (top === self) addEventListener('nkFiles', function (e) {
        var o = document.getElementById('nkList'), d = document.createElement('div'); if (o) o.remove();
        d.id = 'nkList'; d.style.cssText = 'position:fixed;inset:0;z-index:2147483647;overflow:auto;background:#fff;color:#111;font:17px/1.3 sans-serif;padding:6px;pointer-events:auto';
        JSON.parse(e.detail).forEach(function (n, i) {
            var q = document.createElement('div'); q.textContent = n; q.style.cssText = 'padding:10px 8px;border-bottom:1px solid #ccc;cursor:pointer;overflow-wrap:anywhere';
            q.onclick = function (c) { if (!c.isTrusted) return; c.stopPropagation(); d.remove(); phoneNote('file ' + i); };
            d.append(q);
        });
        document.body.append(d);
    });
    addEventListener('click', function (e) {
        var a = e.target.closest && e.target.closest('a[href]'); if (!a || !/^https?:/.test(a.href) || new URL(a.href).host == location.host) return;
        var r = a.getBoundingClientRect(); if (r.width * r.height < innerWidth * innerHeight * 0.6 || getComputedStyle(a).opacity > 0.05 && (a.innerText.trim() || a.querySelector('img,picture,video'))) return;
        e.preventDefault(); e.stopImmediatePropagation(); a.remove(); phoneNote('popup');
    }, true);

    // ---- the picture of a video over the whole screen, for the program ----
    var full = null, outer = null, kept = [];
    function best(playing) {
        var b = null, top = 0;
        [].forEach.call(document.querySelectorAll('video'), function (v) {
            var r = v.getBoundingClientRect(), on = !v.paused && !v.ended, s = r.width * r.height;
            if (!v.readyState || r.width < 100 || r.height < 60 || playing && (!on || r.width < innerWidth * 0.45)) return;
            if (on) s += 1e7; if (on && !v.muted) s += 1e7;
            if (s > top) { top = s; b = v; }
        });
        return [b, top];
    }
    function wide(e, on) {      // the way without the browser's own full screen, for frames that may not use it
        var want = { position: 'fixed', inset: '0', width: '100%', height: '100%', 'max-width': 'none', 'max-height': 'none', margin: '0', padding: '0', border: '0', transform: 'none', 'z-index': '2147483647', background: '#000', 'object-fit': 'contain' };
        if (on) { if (kept.some(function (k) { return k[0] === e; })) return; kept.push([e, e.getAttribute('style')]); for (var n in want) e.style.setProperty(n, want[n], 'important'); }
        else { kept.forEach(function (k) { if (k[1] === null) k[0].removeAttribute('style'); else k[0].setAttribute('style', k[1]); }); kept = []; }
    }
    function loosen(e) {        // nothing around it may cut it off or hold it
        kept.push([e, e.getAttribute('style')]);
        ['transform', 'filter', 'perspective', 'contain', 'backdrop-filter', 'translate', 'scale', 'rotate'].forEach(function (n) { e.style.setProperty(n, 'none', 'important'); });
        e.style.setProperty('overflow', 'visible', 'important'); e.style.setProperty('z-index', '2147483647', 'important');
    }
    function widen(f) {
        function other() { for (var p = f.parentElement; p && p !== document.documentElement; p = p.parentElement) loosen(p); wide(f, true); }
        try { f.requestFullscreen().catch(other); } catch (x) { other(); }
        if (parent !== self) parent.postMessage('nkWide', '*');
    }
    window.nkVideo = function (playing) { if (outer) widen(outer); outer = null; return (full && full.isConnected && (document.fullscreenElement === full || kept.length) ? 'F' : '') + best(playing)[1]; };
    window.nkFill = function () {
        var v = full = best(false)[0]; if (!v) return;
        function other() { wide(v, true); if (parent !== self) parent.postMessage('nkWide', '*'); }
        try { v.requestFullscreen().catch(other); } catch (x) { other(); }
    };
    window.nkEmpty = function () { full = outer = null; if (document.fullscreenElement) document.exitFullscreen().catch(function () { }); wide(null, false); };
    window.nkPlay = function () { if (!full) return; if (full.paused) full.play().catch(function () { }); else full.pause(); };
    window.nkSeek = function (s) { if (full && isFinite(full.duration)) full.currentTime = Math.max(0, Math.min(full.duration - 1, full.currentTime + s)); };
    addEventListener('message', function (e) {
        if (e.data !== 'nkWide') return;
        [].forEach.call(document.querySelectorAll('iframe'), function (f) { 
            if (f.contentWindow !== e.source) return;
            outer = f;       // the program looks again soon; only then the browser allows it
       });
    });
})();
