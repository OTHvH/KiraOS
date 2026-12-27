// Signing in to WhatsApp Web with a code: how far is it? For the program, which shows the next step on the iPhone.
(function () {
    if (location.host != 'web.whatsapp.com' && !/nk-whatsapp|login\.html/.test(location.pathname) || window.nkLink || top !== self) return;
    function shown(e) { var r = e.getBoundingClientRect(); return r.width > 4 && r.height > 4 && getComputedStyle(e).visibility != 'hidden'; }
    function code() {
        var e = document.querySelector('[data-link-code]'), t = e ? e.getAttribute('data-link-code').replace(/[^A-Za-z0-9]/g, '') : '', l, i, n, s;
        if (t.length == 8) return t.toUpperCase();
        e = document.querySelector('[aria-details*="link-device-phone-number-code"]'); t = e ? e.innerText.replace(/[^A-Za-z0-9]/g, '') : ''; if (t.length == 8) return t.toUpperCase();
        l = [].filter.call(document.querySelectorAll('span,div'), function (e) { return !e.children.length && /^[A-Z0-9]$/.test(e.textContent) && shown(e); });      // eight boxes with one letter each, in one line
        for (i = 0; i + 8 <= l.length; i++) { s = l.slice(i, i + 8); n = s[0].getBoundingClientRect().top; if (s.every(function (e) { return Math.abs(e.getBoundingClientRect().top - n) < 4; })) return s.map(function (e) { return e.textContent; }).join(''); }
        return '';
    }
    var beat = 0, gap = 0;
    setInterval(function () { var n = Date.now(); if (beat && n - beat > gap) gap = n - beat; beat = n; }, 500);
    Object.defineProperty(window, 'nkLink', { value: function () {
        var c, in_ = document.querySelector('#side,#pane-side'), g = Math.max(gap, beat ? Date.now() - beat : 0), stage;
        if (in_) stage = 'in'; else if ((c = code())) stage = 'code';
        else if ([].some.call(document.querySelectorAll('input'), function (e) { return shown(e) && /^\s*\+|^$/.test(e.value) && /^(text|tel|)$/.test(e.type); }) && !document.querySelector('canvas')) stage = 'number';
        else if (document.querySelector('canvas,[data-ref]')) stage = 'qr'; else stage = document.querySelector('progress') ? 'loading' : '';
        return JSON.stringify([stage, c || '', g]);
    } });
    Object.defineProperty(window, 'nkBeat', { value: function () { gap = 0; beat = Date.now(); } });
})();
