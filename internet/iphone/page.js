// In every web page: what the Nokia's keys do there. A script on the iPhone cannot press a real finger on a
// page, so clicks, scrolling and typing are made here. window.nkp is called by the program ("Nokia" in
// Scripting) in the page itself; for frames from other sites the page hands it on.
(function () {
    if (window.nkp) return;
    function send(what, a) { try { webkit.messageHandlers.nk.postMessage([what, a === undefined ? '' : a]); } catch (x) { } }
    // Says when the page looks different, so that pictures are taken only then. The program knows this script's word for it.
    var told = 0, later = 0;
    function news() { var n = Date.now(); if (n - told > 120) { told = n; send('news'); } else if (!later) later = setTimeout(function () { later = 0; told = Date.now(); send('news'); }, 130); }
    try {
        new MutationObserver(news).observe(document, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ['class', 'style', 'src', 'hidden', 'open', 'value', 'checked', 'aria-expanded', 'aria-selected', 'aria-hidden', 'width', 'height', 'd', 'srcset'] });
        ['scroll', 'load', 'input', 'change', 'transitionrun', 'transitionend', 'animationstart', 'animationiteration', 'animationend', 'focus', 'blur', 'toggle', 'mouseover'].forEach(function (n) { addEventListener(n, news, { capture: true, passive: true }); });
        if (document.fonts) document.fonts.addEventListener('loadingdone', news);
    } catch (x) { }
    function def(n, f) { Object.defineProperty(window, n, { value: f, enumerable: false }); }
    def('phoneGo', function (u) { send(u == 'popup' ? 'popup' : 'go', String(u)); });
    def('phoneNote', function (t) { if (t == 'popup') send('popup'); });

    var WHAT = 'a[href],button,input,textarea,select,summary,label,[role=button],[role=link],[role=option],[role=tab],[role=menuitem],[role=checkbox],[onclick],[contenteditable=true],video';
    function up(e) { return e.parentElement || (e.getRootNode && e.getRootNode().host) || null; }
    function deep(x, y) { var e = document.elementFromPoint(x, y), n; while (e && e.shadowRoot && (n = e.shadowRoot.elementFromPoint(x, y)) && n !== e) e = n; return e; }
    function active() { var e = document.activeElement; while (e && e.shadowRoot && e.shadowRoot.activeElement) e = e.shadowRoot.activeElement; return e; }
    function writes(e) {
        return !!e && !e.readOnly && !e.disabled && (e.tagName == 'TEXTAREA' || e.isContentEditable || e.tagName == 'INPUT' && !/^(button|submit|reset|checkbox|radio|range|color|file|image|hidden)$/.test(e.type));
    }
    function useful(e) { for (var n = 0; e && n < 6; n++, e = up(e)) if (e.tagName == 'IFRAME' || e.matches(WHAT) || getComputedStyle(e).cursor == 'pointer') return e; return null; }
    // the closest place that does something, when there is nothing right under the arrow
    function beside(x, y, most) {
        var e = deep(x, y), r, i, a, q; if (!e || e.tagName == 'IFRAME' || e.tagName == 'CANVAS' || useful(e)) return null;
        for (r = 4; r <= most; r += 3) for (i = 0; i < 12; i++) {
            a = i * Math.PI / 6; q = deep(x + r * Math.cos(a), y + r * Math.sin(a));
            if (q && q.tagName != 'IFRAME' && useful(q)) return [x + (r + 2) * Math.cos(a), y + (r + 2) * Math.sin(a)];
        }
        return null;
    }
    function mouse(e, kind, x, y, more) {
        var o = { bubbles: true, cancelable: true, composed: true, view: window, clientX: x, clientY: y, screenX: x, screenY: y, button: 0, detail: /click|down|up/.test(kind) ? 1 : 0 };
        for (var k in more) o[k] = more[k];
        if (kind.indexOf('pointer') == 0) { o.pointerId = 1; o.pointerType = 'mouse'; o.isPrimary = true; return e.dispatchEvent(new PointerEvent(kind, o)); }
        return e.dispatchEvent(new MouseEvent(kind, o));
    }
    var over = null;
    function hover(e, x, y) {
        if (over !== e) {
            if (over && over.isConnected) { mouse(over, 'pointerout', x, y, { relatedTarget: e }); mouse(over, 'mouseout', x, y, { relatedTarget: e }); }
            mouse(e, 'pointerover', x, y, { relatedTarget: over }); mouse(e, 'mouseover', x, y, { relatedTarget: over });
            for (var p = e, n = 0; p && n < 12; p = up(p), n++) if (!over || !p.contains(over)) { mouse(p, 'pointerenter', x, y, { bubbles: false }); mouse(p, 'mouseenter', x, y, { bubbles: false }); }
            over = e;
        }
        mouse(e, 'pointermove', x, y); mouse(e, 'mousemove', x, y);
    }
    // The iPhone's own keyboard stays away when the Nokia writes; a finger on the page brings it back.
    function focus(e) {
        if (!e.hasAttribute('data-nkmode')) { e.setAttribute('data-nkmode', e.getAttribute('inputmode') || ''); e.setAttribute('inputmode', 'none'); }
        e.focus({ preventScroll: true });
    }
    addEventListener('touchstart', function (t) {
        var e = t.target && t.target.closest && t.target.closest('[data-nkmode]'); if (!e || !t.isTrusted) return;
        var m = e.getAttribute('data-nkmode'); if (m) e.setAttribute('inputmode', m); else e.removeAttribute('inputmode'); e.removeAttribute('data-nkmode'); if (e === active()) e.blur();
    }, true);
    // somebody uses the page on the iPhone itself: then it must not go dark
    var toldAt = 0;
    ['touchstart', 'keydown', 'input'].forEach(function (k) { addEventListener(k, function (e) { if (e.isTrusted && Date.now() - toldAt > 1000) { toldAt = Date.now(); send('touch'); } }, true); });
    function into(f, m) { f.contentWindow.postMessage({ nkp: m }, '*'); }
    function choose(h) {        // a drop-down list would open outside the picture
        var d = document.createElement('div'); d.id = 'nkList';
        d.style.cssText = 'position:fixed;inset:0;z-index:2147483647;overflow:auto;background:#fff;color:#111;font:17px/1.3 sans-serif;padding:6px';
        [].forEach.call(h.options, function (o) {
            if (o.disabled) return; var q = document.createElement('div'); q.textContent = o.text;
            q.style.cssText = 'padding:10px 8px;border-bottom:1px solid #ccc;cursor:pointer' + (o.selected ? ';font-weight:700;background:#dde' : '');
            q.onclick = function (e) { e.stopPropagation(); d.remove(); h.value = o.value; h.selectedIndex = o.index; h.dispatchEvent(new Event('input', { bubbles: true })); h.dispatchEvent(new Event('change', { bubbles: true })); };
            d.append(q);
        });
        document.body.append(d);
    }
    // s: how much of the page one dot of the Nokia is
    function click(X, Y, s) {
        var x = X, y = Y, h = null, r, a, e;
        for (r = 0; r < 20 && !h; r += 5) for (a = 0; a < (r ? 8 : 1); a++) {
            x = X + r * s * Math.cos(a * .7854); y = Y + r * s * Math.sin(a * .7854); e = deep(x, y); h = e && useful(e); if (h) break;
        }
        if (!h) { x = X; y = Y; e = deep(x, y); }
        if (!e) return '';
        if (e.tagName == 'IFRAME') { r = e.getBoundingClientRect(); into(e, ['click', x - r.left - e.clientLeft, y - r.top - e.clientTop, s]); return 'frame'; }
        if (h && h.tagName == 'SELECT' && !h.multiple && !h.disabled) { choose(h); return 'list'; }
        hover(e, x, y);
        var go = mouse(e, 'pointerdown', x, y, { buttons: 1 }), d = mouse(e, 'mousedown', x, y, { buttons: 1 }), w = e, l;
        l = e.closest('label'); if (l && l.control) w = l.control;
        while (w && !writes(w) && w !== document.body) w = up(w);
        if (w && writes(w)) {
            focus(w);
            try {
                var c = document.caretRangeFromPoint && document.caretRangeFromPoint(x, y), g = getSelection();
                if (w.isContentEditable && c && w.contains(c.startContainer)) { g.removeAllRanges(); g.addRange(c); }
                else if (w.setSelectionRange) w.setSelectionRange(w.value.length, w.value.length);
            } catch (z) { }
        } else if (d) {
            for (w = e; w && w !== document.body && !(w.tabIndex >= 0); w = up(w)) { }
            if (w && w !== document.body) w.focus({ preventScroll: true }); else { a = active(); if (a && a !== document.body && a.blur) a.blur(); }
        }
        mouse(e, 'pointerup', x, y); mouse(e, 'mouseup', x, y);
        a = e.closest('a[href]'); if (a && a.target && a.target != '_self') a.target = '_self';
        mouse(e, 'click', x, y);
        if (e.tagName == 'VIDEO' && !e.controls) { }
        else if (e.tagName == 'VIDEO') { if (e.paused) e.play().catch(function () { }); else e.pause(); }
        return 'ok';
    }
    function scrolls(e, dx, dy) {
        var c = getComputedStyle(e), v = dy ? c.overflowY : c.overflowX, a, b;
        if (!/auto|scroll|overlay/.test(v)) return false;
        a = dy ? e.scrollTop : e.scrollLeft; e.scrollBy({ left: dx, top: dy, behavior: 'instant' }); b = dy ? e.scrollTop : e.scrollLeft;
        return a != b;
    }
    function wheel(x, y, dx, dy, fromFrame) {
        var e = fromFrame || deep(x, y), r, s = document.scrollingElement, a;
        if (e && e.tagName == 'IFRAME' && !fromFrame) { r = e.getBoundingClientRect(); into(e, ['wheel', x - r.left, y - r.top, dx, dy]); return; }
        for (; e && e !== document.body && e !== s; e = up(e)) if (scrolls(e, dx, dy)) return;
        // a menu lies over the page, and the arrow is beside it: then the menu moves, not the page behind it
        e = fromFrame ? null : deep(innerWidth / 2, innerHeight * .6); r = null;
        for (; e && e !== document.body && e !== s; e = up(e)) { if (!r && /auto|scroll/.test(getComputedStyle(e).overflowY) && e.scrollHeight > e.clientHeight + 4) r = e; if (r && getComputedStyle(e).position == 'fixed') { scrolls(r, dx, dy); return; } }
        a = s ? s.scrollTop + s.scrollLeft : 0; scrollBy({ left: dx, top: dy, behavior: 'instant' });
        if (s && a == s.scrollTop + s.scrollLeft) {
            if (document.body && document.body !== s && scrolls(document.body, dx, dy)) return;
            if (parent !== self) parent.postMessage({ nkp: ['unused', dx, dy] }, '*');
        }
    }
    function key(e, name, code) {
        function one(kind) {
            var k = new KeyboardEvent(kind, { key: name, code: name, keyCode: code, which: code, bubbles: true, cancelable: true, composed: true, view: window });
            if (k.keyCode != code) try { Object.defineProperty(k, 'keyCode', { get: function () { return code; } }); Object.defineProperty(k, 'which', { get: function () { return code; } }); } catch (x) { }
            return e.dispatchEvent(k);
        }
        var ok = one('keydown'); if (ok && name == 'Enter') ok = one('keypress'); one('keyup'); return ok;
    }
    function value(e, v) {      // where the page takes no notice of the browser's own way
        var p = e.tagName == 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
        Object.getOwnPropertyDescriptor(p, 'value').set.call(e, v); e.dispatchEvent(new InputEvent('input', { bubbles: true, inputType: 'insertText' }));
    }
    function press(name, text) {
        var e = active(), b, f, s, n;
        if (!e) return;
        if (e.tagName == 'IFRAME') { into(e, ['press', name, text || '']); return; }
        if (name == 'text') {
            b = 'value' in e ? e.value : null;
            if (!document.execCommand('insertText', false, text) && b !== null && e.value == b) value(e, b + text);
        } else if (name == 'Backspace') {
            if (!key(e, name, 8)) return; b = 'value' in e ? e.value : null;
            if (!document.execCommand('delete') && b && e.value == b) value(e, b.slice(0, -1));
        } else if (name == 'Enter') {
            s = location.host == 'web.whatsapp.com' && document.querySelector('#main footer [data-icon*="send"],#main footer [data-testid="send"],#main footer [aria-label="Send"]');
            if (s) { (s.closest('button,[role=button]') || s).click(); return; }
            if (!key(e, name, 13)) return;
            if (e.tagName == 'INPUT') {
                f = e.form; if (!f) return; b = f.querySelector('button:not([type]),button[type=submit],input[type=submit],input[type=image]');
                if (b && !b.disabled) b.click(); else if (f.requestSubmit) f.requestSubmit(); else f.submit();
            } else if (e.tagName == 'TEXTAREA') document.execCommand('insertText', false, '\n');
            else if (e.isContentEditable) document.execCommand('insertLineBreak');
            else if (e.matches('button,a[href],[role=button]')) e.click();
        } else if (name == 'ArrowLeft' || name == 'ArrowRight') {
            n = name == 'ArrowLeft' ? -1 : 1;
            if (!key(e, name, n < 0 ? 37 : 39)) return;
            if (e.setSelectionRange && e.selectionStart !== null) { s = Math.max(0, Math.min(e.value.length, e.selectionStart + n)); try { e.setSelectionRange(s, s); } catch (x) { } }
            else getSelection().modify('move', n < 0 ? 'left' : 'right', 'character');
        } else key(e, name, name == 'Escape' ? 27 : 0);
    }
    function all(f) { [].forEach.call(document.querySelectorAll('iframe'), f); }

    var frameWrites = null, frameFilm = null;
    addEventListener('message', function (e) {
        var m = e.data && e.data.nkp; if (!m || !Array.isArray(m)) return;
        e.stopImmediatePropagation();
        if (e.source === parent && parent !== self) {
            if (m[0] == 'click') click(m[1], m[2], m[3]);
            else if (m[0] == 'wheel') wheel(m[1], m[2], m[3], m[4]);
            else if (m[0] == 'press') press(m[1], m[2]);
            else if (m[0] == 'film') tellFilm(m[1]);
            else if (m[0] == 'seek') seek(m[1]);
            return;
        }
        var from = null; all(function (f) { if (f.contentWindow === e.source) from = f; }); if (!from) return;
        if (m[0] == 'unused') wheel(0, 0, m[1], m[2], up(from));
        else if (m[0] == 'writes') { frameWrites = m[1] ? from : null; if (parent !== self) parent.postMessage({ nkp: ['writes', m[1]] }, '*'); }
        else if (m[0] == 'video') { frameFilm = from; }
    }, true);
    function changed() { if (parent !== self) { var e = active(); parent.postMessage({ nkp: ['writes', writes(e) ? 1 : 0] }, '*'); } }
    addEventListener('focusin', changed, true); addEventListener('focusout', function () { setTimeout(changed, 0); }, true);

    // ---- the picture of a video over the whole screen: clean.js does it in each frame ----
    function tellFilm(on) {
        var there = on && window.nkVideo && parseFloat(nkVideo(false)) > 0;
        if (on) { if (there && !(window.nkStage && nkStage(true)) && window.nkFill) nkFill(); } else { if (window.nkStage) nkStage(false); if (window.nkEmpty) nkEmpty(); }
        all(function (f) { into(f, ['film', on]); });
        if (on) [300, 900].forEach(function (ms) { setTimeout(function () { if (window.nkVideo) nkVideo(false); }, ms); });      // a frame that holds the video gets wide too
        return there ? '1' : '';
    }
    function seek(s) {
        var b = null; [].forEach.call(document.querySelectorAll('video'), function (v) { if (v.readyState && (!b || !v.paused && b.paused || v.clientWidth > b.clientWidth)) b = v; });
        if (b) { if (s) b.currentTime = Math.max(0, b.currentTime + s); else if (b.paused) b.play().catch(function () { }); else b.pause(); }
        else all(function (f) { into(f, ['seek', s]); });
    }

    // the program gives places as parts of what is seen, 0 to 1, because the iPhone may show the page in another size
    function at(u, v) { var w = window.visualViewport, a = w ? w.width : innerWidth, b = w ? w.height : innerHeight; return [(w ? w.offsetLeft : 0) + u * a, (w ? w.offsetTop : 0) + v * b]; }
    if (parent !== self) { def('nkp', {}); }
    else def('nkp', {
        click: function (u, v, dots) { var p = at(u, v); return click(p[0], p[1], (window.visualViewport ? visualViewport.width : innerWidth) / dots); },
        wheel: function (u, v, dx, dy) { var p = at(u, v), k = window.visualViewport || { width: innerWidth, height: innerHeight }; wheel(p[0], p[1], dx * k.width, dy * k.height); },
        hover: function (u, v, pull) {
            var p = at(u, v), e = deep(p[0], p[1]), n = pull ? beside(p[0], p[1], 13) : null, w = window.visualViewport; if (n) { p = n; e = deep(p[0], p[1]); }
            if (e && e.tagName != 'IFRAME') hover(e, p[0], p[1]);
            return n ? ((n[0] - (w ? w.offsetLeft : 0)) / (w ? w.width : innerWidth)).toFixed(5) + ',' + ((n[1] - (w ? w.offsetTop : 0)) / (w ? w.height : innerHeight)).toFixed(5) : '';
        },
        press: press, film: tellFilm, seek: seek,
        closeList: function () { var d = document.getElementById('nkList'); if (d) d.remove(); return d ? '1' : ''; },
        state: function () {
            var e = active(), k = writes(e) || !!e && e.tagName == 'IFRAME' && e === frameWrites, playing = [].some.call(document.querySelectorAll('video'), function (v) { return !v.paused && !v.ended && v.readyState > 1; });
            return JSON.stringify([document.title, location.href, document.readyState != 'complete', k, window.nkView ? nkView() : '', window.nkMove ? 1 : 0, playing ? 1 : 0, Math.round(scrollY)]);
        }
    });

    // ---- windows ----
    window.alert = function (t) { send('alert', String(t)); };
    if (/^(web\.whatsapp\.com)$/.test(location.host)) return;
    var last = '', when = 0, act = 0;
    function site(h) { var p = h.split('.'), n = p.length; return p.slice(n > 2 && p[n - 2].length < 4 && p[n - 1].length < 3 ? -3 : -2).join('.'); }
    addEventListener('click', function (e) { var a = e.target && e.target.closest && e.target.closest('a[href]'); last = a ? a.href : ''; when = act = Date.now(); if (a && a.target) a.target = '_self'; }, true);
    window.open = function (u) {
        try {
            var a = u ? new URL(u, location.href) : null;
            if (a && /^https?:$/.test(a.protocol)) {
                if (Date.now() - act < 3000 && (site(a.hostname) == site(location.hostname) || a.href == last && Date.now() - when < 1500 || /^(accounts\.google\.com|appleid\.apple\.com|login\.microsoftonline\.com|login\.live\.com|www\.facebook\.com)$/.test(a.hostname))) location.href = a.href;
                else send('popup');
            }
        } catch (x) { }
        return { closed: false, close: function () { this.closed = true; }, focus: function () { }, blur: function () { }, postMessage: function () { }, moveTo: function () { }, resizeTo: function () { }, opener: null, location: { href: '', replace: function () { } }, document: { write: function () { }, open: function () { }, close: function () { } } };
    };
})();
