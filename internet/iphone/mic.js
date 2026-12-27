// The Nokia as microphone, for WhatsApp: what its recorder makes (IMA ADPCM, pieces of 256 bytes with 505 numbers, 16000 a
// second) becomes sound again, cleaner: less hiss, no rumble, softer knocks. The same sums as Mic.cs and Clean.cs of the PC program.
(function () {
    if (window.nkMicRaw || location.host != 'web.whatsapp.com' && !/^\/nk-/.test(location.pathname)) return;
    var STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767], TURN = [-1, -1, -1, -1, 2, 4, 6, 8];
    function Unpacker() {
        var piece = new Uint8Array(256), n = 0;
        this.begin = function () { n = 0; };
        this.take = function (b) {
            var o = new Int16Array(505 * Math.floor((n + b.length) / 256)), k = 0, i, j, v, s, c, d;
            for (i = 0; i < b.length; i++) {
                piece[n++] = b[i]; if (n < 256) continue; n = 0;
                v = (piece[0] | piece[1] << 8) << 16 >> 16; s = Math.min(88, piece[2]); o[k++] = v;
                for (j = 8; j < 512; j++) { c = piece[j >> 1] >> 4 * (j & 1) & 15; d = STEPS[s] * (2 * (c & 7) + 1) >> 3; v = Math.max(-32768, Math.min(32767, v + (c > 7 ? -d : d))); s = Math.max(0, Math.min(88, s + TURN[c & 7])); o[k++] = v; }
            }
            return o;
        };
    }
    function Cleaner(soon) {                    // soon: for a call, 45 ms less delay; it then knows less about what comes after a knock
        var N = 512, H = 256, BINS = 257, B = 80, AHEAD = soon ? 3 : 12, BEHIND = 12, i, k, w, al, c, a0, A;
        var ha, hb1, hb2, b0, b1, b2, a1, a2, h1 = 0, h2 = 0, hy1 = 0, hy2 = 0, p1 = 0, p2 = 0, q1 = 0, q2 = 0;
        var block = new Float32Array(B), inBlock = 0, lines = [], level = new Float64Array(AHEAD + 1 + BEHIND).fill(1e-6), gain = 1;
        var shape = new Float64Array(N), cos = new Float64Array(N / 2), sin = new Float64Array(N / 2), input = new Float64Array(N), tail = new Float64Array(N), filled = N - H;
        var smooth = new Float64Array(BINS), low = new Float64Array(BINS), lowNext = new Float64Array(BINS).fill(1e9), before = new Float64Array(BINS), noise = new Float64Array(BINS), frames = 0, SPAN = 90, FLOOR = Math.pow(10, -15 / 20);
        function usual(k) { return N * 0.5 * (k > 165 ? 1e-6 : 3e-6); }
        w = 2 * Math.PI * 110 / 16000; al = Math.sin(w) / (2 * 0.7071); c = Math.cos(w); a0 = 1 + al; ha = (1 + c) / 2 / a0; hb1 = -2 * c / a0; hb2 = (1 - al) / a0;
        w = 2 * Math.PI * 3700 / 16000; A = Math.pow(10, -5 / 40); al = Math.sin(w) / (2 * 1.8); c = Math.cos(w); a0 = 1 + al / A;
        b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = -2 * c / a0; a2 = (1 - al / A) / a0;
        for (i = 0; i < N; i++) shape[i] = Math.sin(Math.PI * (i + 0.5) / N);
        for (i = 0; i < N / 2; i++) { cos[i] = Math.cos(2 * Math.PI * i / N); sin[i] = -Math.sin(2 * Math.PI * i / N); }
        for (i = 0; i <= AHEAD; i++) lines.push(new Float32Array(B));
        for (k = 0; k < BINS; k++) noise[k] = low[k] = smooth[k] = usual(k) / 2.2;
        this.take = function (pcm) {
            var o = new Int16Array((Math.floor(pcm.length / H) + 2) * H), n = 0, i, j, k, x, y, z, r;
            for (i = 0; i < pcm.length; i++) {
                x = pcm[i] / 32768; y = ha * (x - 2 * h1 + h2) - hb1 * hy1 - hb2 * hy2; h2 = h1; h1 = x; hy2 = hy1; hy1 = y;
                z = b0 * y + b1 * p1 + b2 * p2 - a1 * q1 - a2 * q2; p2 = p1; p1 = y; q2 = q1; q1 = z;
                block[inBlock++] = z; if (inBlock < B) continue;
                inBlock = 0; r = knock();
                for (j = 0; j < B; j++) {
                    input[filled++] = r[j]; if (filled < N) continue;
                    hiss(); filled = N - H;
                    for (k = 0; k < H; k++) { x = Math.max(-1, Math.min(1, tail[k])) * 32767; o[n++] = Math.round(x); }
                    tail.copyWithin(0, H); tail.fill(0, N - H); input.copyWithin(0, H);
                }
            }
            return o.subarray(0, n);
        };
        // a knock is loud and short, with quiet 20 to 60 ms before and after it; speech lasts longer
        function knock() {
            var e = 0, i, b = 0, a = 0, s = BEHIND, t = BEHIND, L = level.length, here, edge, alone, limit, want, r, from;
            for (i = 0; i < B; i++) e += block[i] * block[i];
            lines.shift(); lines.push(block.slice()); level.copyWithin(0, 1); level[L - 1] = e / B;
            here = Math.max(level[BEHIND], level[BEHIND - 1], level[BEHIND + 1]); edge = Math.max(here / 30, 1e-5);
            while (s > 0 && level[s - 1] > edge && BEHIND - s < 9) s--;
            while (t < L - 1 && level[t + 1] > edge && t - BEHIND < 9) t++;
            for (i = Math.max(0, s - 4); i < s; i++) b = Math.max(b, level[i]);
            for (i = t + 1; i <= Math.min(L - 1, t + 4); i++) a = Math.max(a, level[i]);
            alone = t - s < 9 && s > 0 && t < L - 1; limit = Math.max(4e-5, 3 * Math.max(a, b)); want = alone && here > limit ? Math.sqrt(limit / here) : 1;
            r = lines[0]; from = gain; gain = want;
            for (i = 0; i < B; i++) r[i] *= from + (want - from) * (i + 1) / B;
            return r;
        }
        function hiss() {
            var re = new Float64Array(N), im = new Float64Array(N), g = new Float64Array(BINS), i, k, p, post, prior, v, turn;
            for (i = 0; i < N; i++) re[i] = input[i] * shape[i];
            fourier(re, im); frames++; turn = frames % (SPAN / 2) == 0;
            for (k = 0; k < BINS; k++) {
                p = re[k] * re[k] + im[k] * im[k]; smooth[k] = 0.8 * smooth[k] + 0.2 * p;
                low[k] = Math.min(low[k], smooth[k]); lowNext[k] = Math.min(lowNext[k], smooth[k]);
                if (turn) { low[k] = lowNext[k]; lowNext[k] = smooth[k]; }
                noise[k] = Math.max(usual(k) / 2, Math.min(2.2 * low[k], N * 0.5 * 4e-5));
                post = p / (noise[k] + 1e-12); prior = 0.94 * before[k] / (noise[k] + 1e-12) + 0.06 * Math.max(post - 1, 0);
                g[k] = Math.max(FLOOR, prior / (1 + prior)); before[k] = g[k] * g[k] * p;
            }
            for (k = 0; k < BINS; k++) { v = (g[Math.max(0, k - 1)] + 2 * g[k] + g[Math.min(BINS - 1, k + 1)]) / 4; re[k] *= v; im[k] *= v; if (k > 0 && k < N / 2) { re[N - k] = re[k]; im[N - k] = -im[k]; } }
            for (i = 0; i < N; i++) im[i] = -im[i];
            fourier(re, im);
            for (i = 0; i < N; i++) tail[i] += re[i] / N * shape[i];
        }
        function fourier(re, im) {
            for (var i = 1, j = 0, t; i < N; i++) { var bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
            for (var n = 2; n <= N; n <<= 1) for (i = 0; i < N; i += n) for (var k = 0, s = 0; k < n / 2; k++, s += N / n) { var a = i + k, b = a + n / 2, x = re[b] * cos[s] - im[b] * sin[s], y = re[b] * sin[s] + im[b] * cos[s]; re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y; }
        }
    }
    // ---- for the page: one microphone, the Nokia ----
    function tell(what, a) { try { webkit.messageHandlers.nk.postMessage([what, a]); } catch (x) { } }
    var mic = null, waiting = [], unpacker = new Unpacker(), cleaner = null, REAL = window.AudioContext;
    function Quiet() { this.close = function () { }; this.addEventListener = function () { }; }
    Quiet.permission = 'granted'; Quiet.maxActions = 0; Quiet.requestPermission = function (f) { if (f) f('granted'); return Promise.resolve('granted'); };
    try { window.Notification = Quiet; } catch (x) { }
    function may(o, old) {
        if (!o || o.name != 'notifications' && o.name != 'microphone' && o.name != 'push') return old ? old(o) : Promise.reject(new TypeError());
        return Promise.resolve({ name: o.name, state: 'granted', status: 'granted', onchange: null, addEventListener: function () { }, removeEventListener: function () { } });
    }
    if (navigator.permissions) { var ask = navigator.permissions.query.bind(navigator.permissions); navigator.permissions.query = function (o) { return may(o, ask); }; }
    else Object.defineProperty(navigator, 'permissions', { configurable: true, value: { query: function (o) { return may(o, null); } } });
    var media = navigator.mediaDevices; if (!media) { media = new EventTarget(); Object.defineProperty(navigator, 'mediaDevices', { configurable: true, value: media }); }
    var real = media.getUserMedia && media.getUserMedia.bind(media), list = media.enumerateDevices ? media.enumerateDevices.bind(media) : function () { return Promise.resolve([]); };
    media.enumerateDevices = function () {
        return list().catch(function () { return []; }).then(function (l) {
            return l.filter(function (d) { return d.kind != 'audioinput'; }).concat([{ deviceId: 'default', groupId: 'nokia', kind: 'audioinput', label: 'Nokia', toJSON: function () { return this; } }]);
        });
    };
    function end() { if (!mic) return; mic.context.close(); mic = null; tell('mic', '0'); }
    function watch(t) {                         // the Nokia records only as long as the page uses the sound
        ours.add(t);
        var stop = t.stop.bind(t), clone = t.clone.bind(t), used = true, m = mic; m.users++;
        t.stop = function () { stop(); if (used) { used = false; if (!--m.users && m == mic) end(); } };
        t.clone = function () { return watch(clone()); };
        t.getSettings = function () { return { deviceId: 'default', groupId: 'nokia', sampleRate: 48000, channelCount: 1 }; };
        return t;
    }
    media.getUserMedia = function (c) {
        if (!c || !c.audio || c.video) return real ? real(c) : Promise.reject(new DOMException('no camera', 'NotFoundError'));
        return new Promise(function (yes, no) {
            function give() { yes(new MediaStream([watch(mic.out.stream.getAudioTracks()[0].clone())])); }
            if (mic && mic.next) { give(); return; }
            waiting.push([give, no]); if (mic) return;
            mic = { context: new REAL(), users: 0, next: 0 }; cleaner = null; unpacker.begin(); sinks = [];
            mic.out = mic.context.createMediaStreamDestination(); mic.spare = new Sink(mic.context); mic.spare.node.connect(mic.out); mic.context.resume();
            tell('mic', '1');
        });
    };
    // Safari's engine spoils a stream that goes from one context into another with a different speed: WhatsApp's recorder got
    // noise that way (calls did not, both sides had 16000). So a context of the page that asks for our stream gets the
    // numbers directly, at its own speed.
    var ours = new WeakSet(), slow = new WeakSet(), sinks = [], CX = (window.BaseAudioContext || REAL).prototype;
    var TAPS = 24, PHASES = 480, table = null;
    function phases() {                         // a steep filter between 16000 numbers a second and more of them
        var t = new Float32Array((PHASES + 1) * TAPS), p, i, x, w, sum;
        for (p = 0; p <= PHASES; p++) {
            for (i = 0, sum = 0; i < TAPS; i++) { x = i - TAPS / 2 + 1 - p / PHASES; w = Math.abs(x) < TAPS / 2 ? .5 + .5 * Math.cos(2 * Math.PI * x / TAPS) : 0; t[p * TAPS + i] = w * (Math.abs(x) < 1e-9 ? 1 : Math.sin(Math.PI * x * .96) / (Math.PI * x)); sum += t[p * TAPS + i]; }
            for (i = 0; i < TAPS; i++) t[p * TAPS + i] /= sum;
        }
        return t;
    }
    function Sink(c) {
        this.c = c; this.node = c.createGain(); this.call = !slow.has(c); this.lead = this.call ? .12 : .3; this.next = 0; this.good = 0; this.dropped = this.gaps = 0;
        this.old = new Float32Array(TAPS); this.at = 0; this.step = 16000 / c.sampleRate; this.fade = true;
        if (!table) table = phases();
    }
    Sink.prototype.faster = function (o) {      // goes on exactly where the last piece ended
        if (this.step == 1) { var e = new Float32Array(o.length); for (var k = 0; k < e.length; k++) e[k] = o[k] / 32768; return e; }
        var all = new Float32Array(TAPS + o.length), r = new Float32Array(Math.ceil(o.length / this.step) + 2), n = 0, i, p, a, v, at = this.at; all.set(this.old);
        for (i = 0; i < o.length; i++) all[TAPS + i] = o[i] / 32768;
        while (at < o.length) { a = Math.floor(at); p = Math.round((at - a) * PHASES) * TAPS; for (i = 0, v = 0; i < TAPS; i++) v += all[a + i + 1] * table[p + i]; r[n++] = v; at += this.step; }
        this.at = at - o.length; this.old = all.slice(o.length); return r.subarray(0, n);
    };
    Sink.prototype.put = function (o, loud) {
        var c = this.c, R = c.sampleRate, now = Math.ceil(c.currentTime * R), ahead, x, a, i, from, t = Date.now();
        if (c.state != 'running') { this.next = 0; return; }
        x = this.faster(o); if (!x.length) return;
        ahead = (this.next - now) / R;
        if (ahead < .006) {                     // too late: a gap, and from now on a little more in store
            if (this.next && ahead > -.5) { this.gaps++; this.lead = Math.min(this.call ? .4 : .8, this.lead + .05); }
            this.next = now + Math.round(this.lead * R); this.good = t; this.fade = true;
        } else if (this.call && ahead > this.lead + (loud < 150 ? .06 : .3)) { this.dropped += x.length / R; this.fade = true; return; }     // it falls behind: pauses are left out first
        if (this.call && t - this.good > 8000) { this.good = t; this.lead = Math.max(.1, this.lead - .03); }
        if (this.fade) { this.fade = false; for (i = 0; i < 96 && i < x.length; i++) x[i] *= i / 96; }
        a = c.createBuffer(1, x.length, R); a.getChannelData(0).set(x);
        from = c.createBufferSource(); from.buffer = a; from.connect(this.node); from.onended = function () { from.disconnect(); };
        from.start(this.next / R); this.next += x.length;
    };
    var source = CX.createMediaStreamSource || REAL.prototype.createMediaStreamSource, taker = CX.createScriptProcessor, where = CX.createMediaStreamSource ? CX : REAL.prototype;
    where.createMediaStreamSource = function (s) {
        var c = this, k; if (!mic || !s || !s.getAudioTracks || !s.getAudioTracks().some(function (t) { return ours.has(t); })) return source.apply(this, arguments);
        sinks = sinks.filter(function (k) { return k.c.state != 'closed'; }).slice(-2); k = new Sink(c); sinks.push(k); cleaner = null; k.node.mediaStream = s; return k.node;
    };
    CX.createScriptProcessor = function (n) { if (n >= 2048) slow.add(this); return taker.apply(this, arguments); };       // WhatsApp's recorder; for it nothing is in a hurry
    function play(o, loud) {
        if (!o.length || !mic) return;
        sinks = sinks.filter(function (k) { return k.c.state != 'closed'; });
        (sinks.length ? sinks : [mic.spare]).forEach(function (k) { try { k.put(o, loud); } catch (x) { } });
        mic.next = 1; var l = waiting; waiting = []; l.forEach(function (w) { w[0](); });
    }
    function inCall() { return sinks.length && sinks.every(function (k) { return k.call; }); }
    // from the program: what the Nokia recorded, as it is; gives how loud it was. '' = it can't record; '-' = it begins anew.
    Object.defineProperty(window, 'nkMicRaw', { value: function (t) {
        if (t === '-') { unpacker.begin(); return '0'; }
        if (!t) { var l = waiting; waiting = []; l.forEach(function (w) { w[1](new DOMException('no microphone', 'NotReadableError')); }); end(); return '0'; }
        if (!mic) return '0';
        var s = atob(t), b = new Uint8Array(s.length), i, o, sum = 0; for (i = 0; i < b.length; i++) b[i] = s.charCodeAt(i);
        o = unpacker.take(b); if (!o.length) return '0'; for (i = 0; i < o.length; i++) sum += o[i] * o[i];
        sum = Math.round(Math.sqrt(sum / o.length)); if (!cleaner) cleaner = new Cleaner(inCall());
        play(cleaner.take(o), sum); return String(sum);
    } });
    Object.defineProperty(window, 'nkMicTest', { value: { Unpacker: Unpacker, Cleaner: Cleaner, sinks: function () { return sinks; } } });
})();
