// The picture of videos in a page, for the Nokia. The iPhone leaves videos out when it takes a picture of a page
// (WebKit bugs 280824 and 198107); what is drawn on a canvas is in it. So each video is drawn a second time, on a canvas
// that lies exactly over it. A video that plays is also sent directly, as small pictures, which is much faster.
// Films from a list (.m3u8) that cannot be drawn are played by hls.js instead of the iPhone's own player.
// Runs in every frame. Nothing here may open the iPhone's own player over the whole screen.
(function () {
    if (window.nkDraws || !window.webkit || !window.HTMLVideoElement) return;
    Object.defineProperty(window, 'nkDraws', { value: 1 });
    var V = HTMLVideoElement.prototype, M = HTMLMediaElement.prototype, playNow = M.play, top0 = parent === self;
    function tell(what, a) { try { return Promise.resolve(webkit.messageHandlers.nk.postMessage([what, a])).catch(function () { }); } catch (x) { return Promise.resolve(); } }

    // ---- inside the page, never over the whole screen of the iPhone ----
    function inline(v) {
        if (!(v instanceof HTMLVideoElement)) return;
        ['playsinline', 'webkit-playsinline'].forEach(function (n) { if (!v.hasAttribute(n)) v.setAttribute(n, ''); });
        if (v.autoPictureInPicture) v.autoPictureInPicture = false;
        if (loose.indexOf(v) < 0 && !document.contains(v)) { loose.push(v); if (loose.length > 20) loose.shift(); }
    }
    var loose = [], leave = V.webkitExitFullscreen, over = 0;
    M.play = function () { try { inline(this); } catch (x) { } return playNow.apply(this, arguments); };
    ['webkitEnterFullscreen', 'webkitEnterFullScreen'].forEach(function (n) { if (n in V) V[n] = function () { tell('sideways', ''); }; });
    ['requestFullscreen', 'webkitRequestFullscreen', 'webkitRequestFullScreen'].forEach(function (n) {
        [Element.prototype, V].forEach(function (P) { if (Object.prototype.hasOwnProperty.call(P, n)) P[n] = function () { tell('sideways', ''); return Promise.reject(new TypeError('not here')); }; });
    });
    if (V.webkitSetPresentationMode) { var mode = V.webkitSetPresentationMode; V.webkitSetPresentationMode = function (m) { if (m == 'inline') mode.call(this, m); else if (m == 'fullscreen') tell('sideways', ''); }; }
    if (V.requestPictureInPicture) V.requestPictureInPicture = function () { return Promise.reject(new TypeError('not here')); };
    addEventListener('webkitbeginfullscreen', function (e) {        // it happened all the same: back into the page
        var v = e.target; over++; try { leave.call(v); } catch (x) { }
        setTimeout(function () { if (v.paused && over < 4) playNow.call(v).catch(function () { }); }, 700); tell('way', 'X over the whole iPhone ' + over);
    }, true);
    addEventListener('loadstart', function (e) { inline(e.target); }, true);
    // YouTube: small films are enough for a small screen, in the form that every iPhone has a part of its own for (H.264).
    // Other forms can cost much more, and then the iPhone gets warm.
    if (/(^|\.)youtube(-nocookie)?\.com$/.test(location.host)) try {
        [window.MediaSource, window.ManagedMediaSource].forEach(function (S) {
            var can = S && S.isTypeSupported; if (!can || S.nkOnly) return; S.nkOnly = 1; S.isTypeSupported = function (t) { return !/vp0?8|vp0?9|av01/i.test(t) && can.call(S, t); };
        });
        localStorage.setItem('yt-player-quality', JSON.stringify({ data: JSON.stringify({ quality: 360, previousQuality: 360 }), expiration: Date.now() + 2592e6, creation: Date.now() }));
    } catch (x) { }

    // ---- the film alone, over everything ----
    // The page stays as it is: the film is drawn on a place of its own, in the browser's top layer, which nothing in the page can
    // cover, cut off or move. Changing the page's own player instead went wrong when YouTube arranged it anew.
    var stage = null, stageAt = 0, scrolled = 0;
    function pick() {
        var b = null, most = 0; [].forEach.call(document.querySelectorAll('video'), function (v) {
            var r = v.getBoundingClientRect(), n = r.width * r.height, o = known.get(v); if (v.readyState < 1 || r.width < 100 || r.height < 56 || o && o.failed) return;
            if (!v.paused && !v.ended) { n += 1e7; if (!v.muted) n += 1e7; } if (n > most) { most = n; b = v; }
        }); return b;
    }
    function unstage() { if (!stage) return; var y = scrolled; stage.box.remove(); stage = null; [300, 900].forEach(function (ms) { setTimeout(function () { if (!stage && top0) scrollTo(0, y); }, ms); }); }
    function setStage(on) {
        if (!on) { unstage(); return false; }
        var v = pick(), d, c, t; if (!v) return false; if (stage) { stage.v = v; return true; }
        scrolled = scrollY; d = document.createElement('div'); c = document.createElement('canvas'); t = document.createElement('div'); d.setAttribute('data-nkstage', ''); d.append(c, t);
        d.style.cssText = 'all:initial!important;position:fixed!important;inset:0!important;width:100vw!important;height:100vh!important;max-width:none!important;max-height:none!important;margin:0!important;padding:0!important;border:0!important;background:#000!important;z-index:2147483647!important;overflow:hidden!important;display:block!important;pointer-events:none!important';
        c.style.cssText = 'all:initial!important;display:block!important;position:absolute!important;left:0!important;top:0!important;width:100%!important;height:100%!important;object-fit:contain!important';
        t.style.cssText = 'all:initial!important;display:block!important;position:absolute!important;left:4%!important;right:4%!important;bottom:5%!important;text-align:center!important;color:#fff!important;font:600 17px/1.25 sans-serif!important;text-shadow:0 0 3px #000,0 0 3px #000,0 1px 3px #000!important;white-space:pre-line!important';
        document.documentElement.append(d); try { d.popover = 'manual'; d.showPopover(); } catch (x) { }
        stage = { box: d, c: c, t: t, v: v, pen: c.getContext('2d') }; stageAt = Date.now(); if (!top0) parent.postMessage('nkWide', '*');
        return true;
    }
    Object.defineProperty(window, 'nkStage', { value: setStage });
    function spoken(v) {                                // the words that belong to the film
        var l = [], i, j, t = v.textTracks; for (i = 0; t && i < t.length; i++) if (t[i].mode == 'showing' && t[i].activeCues) for (j = 0; j < t[i].activeCues.length; j++) l.push(String(t[i].activeCues[j].text || '').replace(/<[^>]*>/g, ''));
        if (!l.length) [].forEach.call(document.querySelectorAll('.caption-window'), function (e) { var q = e.textContent.trim() && [].map.call(e.querySelectorAll('.caption-visual-line'), function (n) { return n.textContent; }).join('\n'); if (q || e.textContent.trim()) l.push(q || e.textContent.trim()); });
        return l.join('\n').slice(0, 160);
    }
    function play(v, o) {                               // one more picture of the film on the stage
        var c = stage.c, a = o.c, f = innerWidth / innerHeight, w = a.width, h = a.height; if (c.width != w || c.height != h) { c.width = w; c.height = h; }
        stage.pen.drawImage(a, 0, 0); var t = spoken(v); if (stage.said !== t) { stage.said = t; stage.t.textContent = t; }
    }
    function write(w, h, t) {                           // the same words in the pictures that go straight to the Nokia
        var n = Math.max(11, Math.round(h * .07)), l = [], i; send.font = '600 ' + n + 'px sans-serif'; send.textAlign = 'center'; send.lineJoin = 'round'; send.lineWidth = n / 4; send.strokeStyle = '#000'; send.fillStyle = '#fff';
        t.split('\n').forEach(function (q) { var a = ''; q.split(/\s+/).forEach(function (x) { if (a && send.measureText(a + ' ' + x).width > w * .92) { l.push(a); a = x; } else a = a ? a + ' ' + x : x; }); if (a) l.push(a); }); l = l.slice(-3);
        for (i = 0; i < l.length; i++) { var y = h * .95 - (l.length - 1 - i) * n * 1.25; send.strokeText(l[i], w / 2, y); send.fillText(l[i], w / 2, y); }
    }

    // ---- drawing ----
    var WAYS = ['1', '2', '3'], known = new WeakMap(), small = document.createElement('canvas'), out = document.createElement('canvas'); small.width = 16; small.height = 9;
    var see = small.getContext('2d', { willReadFrequently: true }), send = out.getContext('2d');
    var want = { until: 0, k: 1, gap: 90 }, busy = 0, big = document.createElement('canvas'), bigPen = big.getContext('2d');          // k: dots of the Nokia for one dot of the page
    function of(v) {
        var o = known.get(v); if (o && o.src === (v.currentSrc || v.src || v.srcObject)) return o;
        if (o) { if (o.hls) { if (/^(blob:.*)?$/.test(v.src || v.currentSrc)) return o; try { o.hls.destroy(); } catch (x) { } } if (o.c) o.c.remove(); }
        o = { src: v.currentSrc || v.src || v.srcObject, way: 0, dark: 0, at: -1, from: null, seen: false, tainted: false, failed: false, told: '' }; known.set(v, o); return o;
    }
    function list(v, o) { return !o.hls && !/^(blob|data):/.test(o.src) && typeof o.src == 'string' && (/\.m3u8(\?|#|$)|\/hls_|mpegurl/i.test(o.src) || o.src && v.duration === Infinity); }
    function say(o, t) { if (o.told != t) { o.told = t; tell('way', t); } }
    function take(v, o) {                               // the picture of now, on o.c
        var w = Math.min(480, v.videoWidth), h = Math.round(w * v.videoHeight / v.videoWidth), c = o.c;
        if (!c) { c = o.c = document.createElement('canvas'); c.setAttribute('data-nkdraw', ''); c.setAttribute('aria-hidden', 'true'); o.pen = c.getContext('2d'); }
        if (c.width != w || c.height != h) { c.width = w; c.height = h; }
        if (o.way == 0) o.pen.drawImage(v, 0, 0, w, h);
        else if (o.way == 1) {                          // two other ways to get the same picture, where the first gives black
            if (!o.wait && window.createImageBitmap) { o.wait = 1; createImageBitmap(v, { resizeWidth: w, resizeHeight: h }).then(function (b) { o.pen.drawImage(b, 0, 0, w, h); b.close && b.close(); }).catch(function () { }).then(function () { o.wait = 0; }); }
        } else if (window.VideoFrame) { var f = new VideoFrame(v); try { o.pen.drawImage(f, 0, 0, w, h); } finally { f.close(); } }
        o.at = v.currentTime; o.drawn = Date.now();
    }
    function look(v, o) {                               // is there anything to see on it?
        if (o.seen || o.failed || Date.now() < (o.next || 0)) return; o.next = Date.now() + 300;
        var a, i, n = 0;
        try { see.drawImage(o.c, 0, 0, 16, 9); a = see.getImageData(0, 0, 16, 9).data; }
        catch (x) {
            if (!x || x.name != 'SecurityError') return;
            // from another server: it can be shown but not read
            see = (small = document.createElement('canvas')).getContext('2d', { willReadFrequently: true }); small.width = 16; small.height = 9;
            if (list(v, o)) { other(v, o); return; }
            o.tainted = o.seen = true; say(o, 'B'); return;
        }
        for (i = 0; i < a.length; i += 4) n = Math.max(n, a[i], a[i + 1], a[i + 2]);
        if (n > 24) { o.seen = true; say(o, (o.hls ? 'H' : 'A') + WAYS[o.way]); return; }
        if (o.from === null) o.from = v.currentTime;
        if (v.currentTime - o.from > 1.6) {             // dark for so long: the next way
            o.from = null;
            if (list(v, o)) other(v, o);
            else if (o.way < 2) o.way++;
            else { o.way = 0; if (++o.dark > 2 && !o.failed) { say(o, (v.mediaKeys || v.webkitKeys ? 'X copy protection' : 'X black') + (o.hls ? ' H' : /^blob:/.test(o.src) ? ' M' : ' F')); if (o.dark > 6) o.failed = true; } }
        }
    }
    function box(v) {                                   // where the film is inside the place of the player
        var s = getComputedStyle(v), W = v.clientWidth, H = v.clientHeight, a = v.videoWidth, b = v.videoHeight, k = s.objectFit == 'cover' ? Math.max(W / a, H / b) : s.objectFit == 'fill' ? 0 : Math.min(W / a, H / b);
        return k ? [(W - a * k) / 2, (H - b * k) / 2, a * k, b * k] : [0, 0, W, H];
    }
    function within(W, H, v) { var k = Math.min(W / v.videoWidth, H / v.videoHeight), a = v.videoWidth * k, b = v.videoHeight * k; return [(W - a) / 2, (H - b) / 2, a, b]; }
    function put(v, o) {                                // the canvas exactly over the player, below the page's own buttons
        var c = o.c, s = getComputedStyle(v), st = c.style, r, q; if (!v.parentNode) return;
        if (c.previousSibling !== v) v.parentNode.insertBefore(c, v.nextSibling);
        var fixed = s.position == 'fixed', key = [v.offsetLeft, v.offsetTop, v.offsetWidth, v.offsetHeight, s.position, s.zIndex, s.objectFit, s.transform, s.visibility, s.opacity, s.display].join();
        if (o.key != key) {
            o.key = key; o.dx = o.dy = 0;
            st.cssText = 'pointer-events:none!important;margin:0!important;padding:0!important;border:0!important;float:none!important;right:auto!important;bottom:auto!important;min-width:0!important;min-height:0!important;filter:none!important;transition:none!important;animation:none!important;box-sizing:border-box!important;background:' + (s.objectFit == 'contain' ? '#000' : 'transparent');
            var set = { position: fixed ? 'fixed' : 'absolute', left: (fixed ? 0 : v.offsetLeft) + 'px', top: (fixed ? 0 : v.offsetTop) + 'px', width: v.offsetWidth + 'px', height: v.offsetHeight + 'px', 'z-index': s.zIndex, 'object-fit': s.objectFit, 'object-position': s.objectPosition, transform: s.transform, visibility: s.visibility, opacity: s.opacity, display: s.display == 'none' ? 'none' : 'block', 'max-width': 'none', 'max-height': 'none' };
            for (var n in set) st.setProperty(n, set[n], 'important');
        }
        r = v.getBoundingClientRect(); q = c.getBoundingClientRect();
        if (Math.abs(r.left - q.left) > .7 || Math.abs(r.top - q.top) > .7) {
            if ((o.tries = (o.tries || 0) + 1) > 40) return;
            o.dx += r.left - q.left; o.dy += r.top - q.top; st.setProperty('left', (fixed ? 0 : v.offsetLeft) + o.dx + 'px', 'important'); st.setProperty('top', (fixed ? 0 : v.offsetTop) + o.dy + 'px', 'important');
        } else o.tries = 0;
    }
    function words(v, r) {                              // words that lie over the film: the direct pictures get them too
        var t = spoken(v), l = []; if (t) return t;
        [].forEach.call(document.querySelectorAll('[class*="caption" i],[class*="subtitle" i]'), function (e) {
            var x = e.textContent.trim(); if (!x || x.length > 160 || l.length > 3 || /^(BUTTON|A|STYLE|SCRIPT)$/.test(e.tagName) || e.querySelector('[class*="caption" i],[class*="subtitle" i],button')) return; var q = e.getBoundingClientRect();
            if (q.width > 10 && q.height > 5 && q.left < r.right && q.right > r.left && q.top < r.bottom && q.bottom > r.top && getComputedStyle(e).visibility != 'hidden' && l.indexOf(x) < 0) l.push(x);
        });
        return l.join('\n').slice(0, 160);
    }
    function clip(v, r) {                               // how much of the film can be seen: a bar of the page may lie over its edge
        var p = v, q, n, a = Math.max(0, r.top), b = Math.min(innerHeight, r.bottom), x = (Math.max(0, r.left) + Math.min(innerWidth, r.right)) / 2, half = (a + b) / 2;
        for (n = 0; n < 5 && p.parentElement && p.parentElement !== document.body; n++) { q = p.parentElement.getBoundingClientRect(); if (q.width > r.width * 1.1 || q.height > r.height * 1.25) break; p = p.parentElement; }
        function over1(y) { var e = document.elementFromPoint(x, y); return !!e && !p.contains(e) && !e.contains(p); }
        while (a < half && over1(a + 1)) a += 4; while (b > half && over1(b - 2)) b -= 4;
        return [Math.max(0, r.left), a, Math.min(innerWidth, r.right), b];
    }
    function direct(v, o) {                             // straight to the Nokia
        var on = stage && stage.v === v, r = on ? { left: 0, top: 0, right: innerWidth, bottom: innerHeight, width: innerWidth, height: innerHeight } : v.getBoundingClientRect(), now = Date.now(), k = want.k, w, h, b;
        if (now > want.until || o.tainted || !o.seen || r.width < 90) return;
        if (!on && now > (o.asked || 0)) { o.asked = now + 500; o.words = words(v, r); o.clip = clip(v, r); } if (busy > 1) return;
        var c = on ? [0, 0, r.width, r.height] : [Math.max(r.left, o.clip[0]), Math.max(r.top, o.clip[1]), Math.min(r.right, o.clip[2]), Math.min(r.bottom, o.clip[3])], W = c[2] - c[0], H = c[3] - c[1]; if (W < 60 || H < 40) return;
        w = Math.max(8, Math.round(W * k)); h = Math.max(8, Math.round(H * k)); if (w > 640) { h = Math.round(h * 640 / w); w = 640; }
        if (out.width != w || out.height != h) { out.width = w; out.height = h; }
        send.fillStyle = '#000'; send.fillRect(0, 0, w, h); b = on ? within(r.width, r.height, v) : box(v); var f = w / W * (on ? 1 : r.width / v.clientWidth), X = (r.left - c[0]) * w / W, Y = (r.top - c[1]) * w / W, from = o.c, q = Math.round(2 * b[2] * f), z;
        try {
            if (o.way == 0) {                           // first to twice the size, then to the size of the Nokia: no jagged lines
                if (v.videoWidth > 1.3 * q) { z = Math.round(2 * b[3] * f); if (big.width != q || big.height != z) { big.width = q; big.height = z; } bigPen.drawImage(v, 0, 0, q, z); from = big; } else from = v;
                o.sent = now;
            }
            send.imageSmoothingQuality = 'high'; send.drawImage(from, X + b[0] * f, Y + b[1] * f, b[2] * f, b[3] * f); if (on ? stage.said : o.words) write(w, h, on ? stage.said : o.words); up([c[0], c[1], W, H, innerWidth, innerHeight], out.toDataURL('image/jpeg', .88));
        }
        catch (x) { out = document.createElement('canvas'); send = out.getContext('2d'); o.tainted = true; }
    }
    function up(r, picture) {                           // from a frame to the page around it, until the page itself
        if (!top0) { parent.postMessage({ nkf: ['film', r, picture] }, '*'); return; }
        busy++; var done = false, end = function () { if (!done) { done = true; busy--; } }; setTimeout(end, 1500);
        tell('film', JSON.stringify([r[0] / innerWidth, r[1] / innerHeight, r[2] / innerWidth, r[3] / innerHeight]) + '|' + picture.slice(picture.indexOf(',') + 1)).then(end);
    }
    function wanted(ms, k, gap) { want = { until: Date.now() + ms, k: k, gap: gap || 90 }; [].forEach.call(document.querySelectorAll('iframe'), function (f) { var w = f.clientWidth; if (w > 90) f.contentWindow.postMessage({ nkf: ['want', ms, k, gap] }, '*'); }); }
    addEventListener('message', function (e) {
        var m = e.data && e.data.nkf; if (!Array.isArray(m)) return; e.stopImmediatePropagation();
        if (m[0] == 'want' && e.source === parent && !top0) wanted(m[1], m[2], m[3]);
        else if (m[0] == 'film') [].forEach.call(document.querySelectorAll('iframe'), function (f) {
            if (f.contentWindow !== e.source) return; var q = f.getBoundingClientRect(), r = m[1], a = q.left + f.clientLeft, b = q.top + f.clientTop;
            if (a + r[0] < -1 || b + r[1] < -1 || a + r[0] + r[2] > innerWidth + 1 || b + r[1] + r[3] > innerHeight + 1) return;
            up([a + r[0], b + r[1], r[2], r[3]], m[2]);
        });
    }, true);
    if (top0) Object.defineProperty(window, 'nkWant', { value: wanted });

    function tick() {
        if (stage) {
            if (!stage.box.isConnected) document.documentElement.append(stage.box);
            if (stage.box.popover && !stage.box.matches(':popover-open')) try { stage.box.showPopover(); } catch (x) { }
            if (!stage.v.isConnected || (stage.v.paused || stage.v.readyState < 2) && Date.now() - stageAt > 1000) { var other1 = pick(); stageAt = Date.now(); if (other1) stage.v = other1; else if (!stage.v.isConnected) unstage(); }
        }
        var l = [].slice.call(document.querySelectorAll('video')), best = null, size = 0, runs = false;
        loose = loose.filter(function (v) { return v.isConnected && l.indexOf(v) < 0; }); l = l.concat(loose);
        l.forEach(function (v) {
            inline(v); if (!v.paused && !v.ended) runs = true; if (v.readyState < 2 || !v.videoWidth) return;
            var r = v.getBoundingClientRect(), o = of(v), s;
            if (!(stage && stage.v === v)) if (r.width < 40 || r.height < 30 || r.bottom < 0 || r.right < 0 || r.top > innerHeight || r.left > innerWidth) return;
            try {
                // while its pictures go to the Nokia directly, the canvas in the page is only needed now and then
                if (!o.failed && (o.at != v.currentTime || !o.drawn) && !(o.seen && o.way == 0 && Date.now() - (o.sent || 0) < 400 && Date.now() - o.drawn < 900)) { take(v, o); look(v, o); }
                if (o.failed) { if (stage && stage.v === v) unstage(); if (o.c && o.c.isConnected) o.c.remove(); return; }
                put(v, o); if (stage && stage.v === v) play(v, o);
            } catch (x) { if (!o.oops) { o.oops = 1; say(o, 'X ' + String(x && x.name || x).slice(0, 30)); } }
            s = r.width * r.height; if (stage && stage.v === v) s = 1e9; if (!v.paused && !v.ended && s > size) { size = s; best = [v, o]; }
        });
        if (best) direct(best[0], best[1]);
        return runs;
    }
    (function again() { var t = Date.now(), on = true; try { on = tick(); } catch (x) { } setTimeout(again, on ? Math.max(15, (Date.now() < want.until ? want.gap : 90) - Date.now() + t) : 350); })();

    // ---- films from a list, with hls.js. It feeds the player piece by piece, and then the picture can be drawn ----
    function library() {
        if (window.nkHls) return Promise.resolve(window.nkHls);
        return tell('hls', top0 ? '1' : '').then(function (code) {
            if (window.nkHls) return window.nkHls; if (typeof code != 'string') return null;
            var box = { exports: {} }; (new Function('module', 'exports', code)).call(window, box, box.exports); Object.defineProperty(window, 'nkHls', { value: box.exports }); return window.nkHls;
        }).catch(function () { return null; });
    }
    function Loader() { this.stats = { aborted: false, loaded: 0, retry: 0, total: 0, chunkCount: 0, bwEstimate: 0, loading: { start: 0, first: 0, end: 0 }, parsing: { start: 0, end: 0 }, buffering: { start: 0, first: 0, end: 0 } }; }
    Loader.prototype = {
        load: function (c, cfg, on) {
            var s = this.stats, self = this; this.context = c; s.loading.start = performance.now();
            window.nkBytes(c.url, c.rangeStart || 0, c.rangeEnd || 0).then(function (b) {
                if (s.aborted) return; s.loading.first = s.loading.end = performance.now(); s.loaded = s.total = b.length;
                on.onSuccess({ url: c.url, code: 200, data: c.responseType == 'arraybuffer' ? b.buffer.slice(b.byteOffset, b.byteOffset + b.length) : new TextDecoder().decode(b) }, s, c, null);
            }).catch(function (x) { if (!s.aborted) on.onError({ code: 0, text: String(x) }, c, null, s); });
        },
        abort: function () { this.stats.aborted = true; }, destroy: function () { this.stats.aborted = true; }, getCacheAge: function () { return null; }, getResponseHeader: function () { return null; }
    };
    function other(v, o) {
        if (o.trying || !window.nkBytes) return; o.trying = true; var url = o.src, at = v.currentTime, live = v.duration === Infinity;
        library().then(function (H) {
            if (!H || !H.isSupported()) { o.failed = true; say(o, 'X list ' + (H ? 'no player' : 'no help')); return; }
            var h = new H({ enableWorker: false, loader: Loader, startPosition: live ? -1 : at, capLevelToPlayerSize: true, maxBufferLength: 20, maxMaxBufferLength: 30, backBufferLength: 20, startLevel: 0 });
            h.on(H.Events.MANIFEST_PARSED, function () { h.autoLevelCapping = Math.max(0, h.levels.filter(function (l) { return !l.height || l.height <= 400; }).length - 1); playNow.call(v).catch(function () { }); });
            h.on(H.Events.ERROR, function (e, d) { if (d.fatal) { if (d.type == 'mediaError' && !o.again) { o.again = 1; h.recoverMediaError(); } else { say(o, 'X list ' + d.details); } } });
            o.hls = h; h.loadSource(url); h.attachMedia(v); o.way = 0; o.from = null; o.dark = 0;
        });
    }
})();
