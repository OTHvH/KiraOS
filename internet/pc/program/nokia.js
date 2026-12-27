// For WhatsApp: the Nokia is its microphone, and its notices are taken as switched on (the Nokia shows none).
(function () {
    if (location.host != 'web.whatsapp.com' && location.pathname != '/nk-whatsapp-test.html') return;
    function Quiet() { this.close = function () { }; this.addEventListener = function () { }; }
    Quiet.permission = 'granted'; Quiet.maxActions = 0;
    Quiet.requestPermission = function (f) { if (f) f('granted'); return Promise.resolve('granted'); };
    window.Notification = Quiet;
    var ask = navigator.permissions.query.bind(navigator.permissions);
    navigator.permissions.query = function (o) {
        if (!o || o.name != 'notifications' && o.name != 'microphone' && o.name != 'push') return ask(o);
        return Promise.resolve({ name: o.name, state: 'granted', status: 'granted', onchange: null, addEventListener: function () { }, removeEventListener: function () { } });
    };
    var media = navigator.mediaDevices; if (!media) return;
    var real = media.getUserMedia.bind(media), list = media.enumerateDevices.bind(media), mic = null, waiting = [];
    media.enumerateDevices = function () {
        return list().then(function (l) {
            return l.filter(function (d) { return d.kind != 'audioinput'; }).concat([{ deviceId: 'default', groupId: 'nokia', kind: 'audioinput', label: 'Nokia', toJSON: function () { return this; } }]);
        });
    };
    function end() { if (!mic) return; mic.context.close(); mic = null; phoneMic('0'); }
    function watch(t) {     // the Nokia records only as long as the page uses the sound
        var stop = t.stop.bind(t), clone = t.clone.bind(t), used = true, m = mic; m.users++;
        t.stop = function () { stop(); if (used) { used = false; if (!--m.users && m == mic) end(); } };
        t.clone = function () { return watch(clone()); };
        t.getSettings = function () { return { deviceId: 'default', groupId: 'nokia', sampleRate: 16000, channelCount: 1 }; };
        return t;
    }
    media.getUserMedia = function (c) {
        if (!c || !c.audio || c.video) return real(c);
        return new Promise(function (yes, no) {
            function give() { yes(new MediaStream([watch(mic.out.stream.getAudioTracks()[0].clone())])); }
            if (mic && mic.next) { give(); return; }
            waiting.push([give, no]); if (mic) return;
            mic = { context: new AudioContext({ sampleRate: 16000 }), users: 0, next: 0 };
            mic.out = mic.context.createMediaStreamDestination(); mic.context.resume();
            phoneMic('1');
        });
    };
    // from the program: a piece of sound, or '' when the Nokia can't record
    window.nkMic = function (t) {
        var l = waiting, i, s, a, b, n;
        if (!mic) return;
        if (!t) { waiting = []; l.forEach(function (w) { w[1](new DOMException('no microphone', 'NotReadableError')); }); end(); return; }
        s = atob(t); n = s.length / 2; a = mic.context.createBuffer(1, n, 16000); b = a.getChannelData(0);
        for (i = 0; i < n; i++) b[i] = ((s.charCodeAt(2 * i) | s.charCodeAt(2 * i + 1) << 8) << 16 >> 16) / 32768;
        var from = mic.context.createBufferSource(); from.buffer = a; from.connect(mic.out);
        var now = mic.context.currentTime; if (mic.next < now + 0.02) mic.next = now + 0.5;
        from.start(mic.next); mic.next += n / 16000;
        waiting = []; l.forEach(function (w) { w[0](); });
    };
})();
