// The sound of videos, voice messages, music and calls in a page, for the Nokia: 16000 numbers a second, one channel,
// in pieces of 64 ms. Runs in every frame, before the page's own scripts. The engine of the iPhone cannot hand out the
// sound of a player as Chrome does on the PC, so there are four ways:
//   put    a page that feeds its player piece by piece (YouTube): we read the same pieces
//   list   a film in a list of small files (.m3u8): we read them too
//   file   a film in one file: only the parts with sound are read
//   hear   all else (voice messages, calls, music made by the page): listened to while it plays
// With the first three the sound goes to the Nokia ahead of time, so that it is heard there together with its picture.
(function () {
    if (window.nkSound || !window.webkit || !window.HTMLMediaElement) return;
    var RATE = 16000, N = 1024, AHEAD = 1.95, FADE = 160, P = HTMLMediaElement.prototype;
    var AC = window.AudioContext, OC = window.OfflineAudioContext, MUTED = Object.getOwnPropertyDescriptor(P, 'muted');
    if (!AC || !OC || !MUTED) return;
    Object.defineProperty(window, 'nkSound', { value: 1 });
    var realPlay = P.play, realConnect = AudioNode.prototype.connect, realDisconnect = AudioNode.prototype.disconnect, realFetch = window.fetch;

    // ---- to the program ----
    var there = true, askedAt = 0;              // is a Nokia connected? If not, the iPhone plays by itself
    function tell(what, a) {
        try { return Promise.resolve(webkit.messageHandlers.nk.postMessage([what, a])).catch(function () { }); } catch (x) { return Promise.resolve(); }
    }
    function answer(v) { var now = v !== 0 && v !== '0'; if (now != there) { there = now; loud(); } }
    var STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767], TURN = [-1, -1, -1, -1, 2, 4, 6, 8];
    var value = 0, step = 0, silent = 99;
    function piece(a, how) {                    // IMA ADPCM, two numbers in a byte
        var o = new Uint8Array(6 + N / 2), top = 0, sum = 0, i, v, d, m, q, s = '';
        o[0] = 65; o[1] = N / 2 & 255; o[2] = N / 2 >> 8; o[3] = value & 255; o[4] = value >> 8 & 255; o[5] = step;
        for (i = 0; i < N; i++) {
            v = Math.max(-32768, Math.min(32767, Math.round(a[i] * 32767))); if (Math.abs(v) > top) top = Math.abs(v); sum += v * v;
            d = v - value; q = STEPS[step]; m = Math.min(7, Math.floor(Math.abs(d) * 4 / q)); q = q * (2 * m + 1) >> 3;
            value = Math.max(-32768, Math.min(32767, value + (d < 0 ? -q : q))); step = Math.max(0, Math.min(88, step + TURN[m]));
            o[6 + (i >> 1)] |= (m | (d < 0 ? 8 : 0)) << 4 * (i & 1);
        }
        silent = top > 40 ? 0 : silent + 1; if (silent > 90) return;            // six seconds of silence: nothing to send
        for (i = 0; i < o.length; i++) s += String.fromCharCode(o[i]);
        tell('sound', how + Math.round(Math.sqrt(sum / N)) + ':' + btoa(s)).then(answer);
    }

    // ---- several at the same time become one ----
    var sources = [], leader = null;
    function Source(how) { this.how = how; this.b = new Float32Array(8 * N); this.n = 0; this.at = 0; sources.push(this); }
    Source.prototype.put = function (a) {
        if (!there) { if (Date.now() - askedAt > 2000) { askedAt = Date.now(); tell('sound?', '').then(answer); } this.n = 0; return; }
        this.at = Date.now();
        if (this.n + a.length > this.b.length) this.n = 0;
        this.b.set(a, this.n); this.n += a.length;
        if (leader !== this && (!leader || Date.now() - leader.at > 250)) leader = this;
        if (leader !== this) return;
        while (this.n >= N) {
            var o = new Float32Array(N), how = this.how;
            sources.forEach(function (s) {
                var k = Math.min(N, s.n), i; if (!k || Date.now() - s.at > 400) return;
                for (i = 0; i < k; i++) o[i] += s.b[i];
                s.b.copyWithin(0, k, s.n); s.n -= k; if (s.how == '!') how = '!';
            });
            piece(o, how);
        }
    };
    Source.prototype.end = function () { sources = sources.filter(function (s) { return s !== this; }, this); if (leader === this) leader = null; };

    // ---- hear: listened to while it plays ----
    function thinner(from) {                    // from the page's own speed to 16000
        var left = 0, last = 0, k = from / RATE, low = 0, a = 1 - Math.exp(-2 * Math.PI * 6500 / from);
        return function (x) {
            if (from == RATE) return x.slice();
            var o = new Float32Array(Math.ceil(x.length / k) + 1), n = 0, i, v;
            for (i = 0; i < x.length; i++) { low += a * (x[i] - low); v = from > RATE ? low : x[i]; while (left < 1) { o[n++] = last + (v - last) * left; left += k; } left -= 1; last = v; }
            return o.subarray(0, n);
        };
    }
    var ways = new WeakMap(), mine = null;
    function wayOf(c) {                         // for each context: a node that listens, and one that the iPhone's own speaker gets
        var w = ways.get(c); if (w) return w;
        w = { taker: c.createScriptProcessor(1024, 1, 1), own: c.createGain(), source: null, live: 0, quiet: 0 }; ways.set(c, w);
        var thin = thinner(c.sampleRate);
        w.taker.onaudioprocess = function (e) {
            var a = e.inputBuffer.getChannelData(0), i, any = false;
            for (i = 0; i < a.length && !any; i++) any = Math.abs(a[i]) > .0005;
            w.quiet = any ? 0 : w.quiet + 1;
            if (w.quiet > 400) { if (w.source) { w.source.end(); w.source = null; } return; }
            if (!w.source) w.source = new Source('');
            w.source.how = w.live ? '!' : ''; w.source.put(thin(a));
        };
        realConnect.call(w.taker, c.destination); w.own.gain.value = there ? 0 : 1; realConnect.call(w.own, c.destination);
        owns.push(w); return w;
    }
    var owns = [];
    function real(d) { return window.AudioDestinationNode && d instanceof AudioDestinationNode && !(d.context instanceof OC); }
    AudioNode.prototype.connect = function (d) {
        if (!real(d) || d.context.state == 'closed') return realConnect.apply(this, arguments);
        try { var w = wayOf(d.context), out = arguments[1] || 0; realConnect.call(this, w.taker, out); realConnect.call(this, w.own, out); return d; }
        catch (x) { return realConnect.apply(this, arguments); }
    };
    AudioNode.prototype.disconnect = function (d) {
        if (!real(d) || !ways.has(d.context)) return realDisconnect.apply(this, arguments);
        var w = ways.get(d.context); try { realDisconnect.call(this, w.taker); } catch (x) { } try { realDisconnect.call(this, w.own); } catch (x) { }
    };
    function context() {
        if (!mine) mine = new AC({ sampleRate: RATE });
        if (mine.state != 'running') mine.resume().catch(function () { });
        return mine;
    }

    // ---- bytes from a server: the page's own way first, then the program's, which no page can forbid ----
    var blocked = {};
    function bytes(url, from, to) {
        var h = new URL(url, location.href), part = to > 0 ? 'bytes=' + from + '-' + (to - 1) : '';
        function other() {
            return tell('get', JSON.stringify([h.href, part, location.href])).then(function (s) {
                if (!s || typeof s != 'string') { blocked[h.origin] = 0; throw new Error('nothing came'); }
                var t = atob(s), b = new Uint8Array(t.length), i; for (i = 0; i < t.length; i++) b[i] = t.charCodeAt(i); return b;
            });
        }
        if (blocked[h.origin]) return other();
        return realFetch.call(window, h.href, part ? { headers: { Range: part } } : {}).then(function (r) {
            if (part && r.status == 200 && +r.headers.get('content-length') > 4e6) { r.body && r.body.cancel(); throw new Error('all of it'); }
            if (!r.ok) throw new Error(r.status); return r.arrayBuffer();
        }).then(function (b) { return new Uint8Array(b); }, function () { blocked[h.origin] = 1; return other(); });
    }

    // ---- sound as it is packed in films (AAC): frames with their time ----
    function Track() { this.f = []; this.size = 0; this.made = []; this.busy = false; this.bad = 0; }
    Track.prototype.add = function (l) {        // frames of one piece, in order
        if (!l.length) return;
        var a = l[0].t - .001, b = l[l.length - 1].t + .001, f = this.f, i = 0, j, k;
        for (j = f.length; i < j;) { k = i + j >> 1; if (f[k].t < a) i = k + 1; else j = k; }
        for (k = i; k < f.length && f[k].t <= b; k++) this.size -= f[k].b.length;
        if (l.length < 20000) f.splice.apply(f, [i, k - i].concat(l)); else this.f = f.slice(0, i).concat(l, f.slice(k));
        l.forEach(function (x) { this.size += x.b.length; }, this);
        var S = a, E = b; if (k > i) this.made = this.made.filter(function (m) { return m.to < S || m.from > E; });
    };
    Track.prototype.spare = function (at) {     // not more than 24 MB; what is furthest behind goes first
        while (this.size > 24e6 && this.f.length && this.f[0].t < at - 30) this.size -= this.f.shift().b.length;
    };
    Track.prototype.find = function (t) { var i = 0, j = this.f.length, k; while (i < j) { k = i + j >> 1; if (this.f[k].t + this.f[k].d <= t + 1e-4) i = k + 1; else j = k; } return i; };
    Track.prototype.cut = function (a, b) { this.f = this.f.filter(function (x) { return x.t < a || x.t >= b; }); this.size = this.f.reduce(function (s, x) { return s + x.b.length; }, 0); };
    function unpack(l) {                        // frames with the head that makes each one readable by itself
        var n = 0, o, i, k, c, z; l.forEach(function (x) { n += x.b.length + 7; }); o = new Uint8Array(n); n = 0;
        for (i = 0; i < l.length; i++) {
            c = l[i].c; k = l[i].b.length + 7;
            o[n] = 0xFF; o[n + 1] = 0xF1; o[n + 2] = c.kind - 1 << 6 | c.speed << 2 | c.channels >> 2; o[n + 3] = (c.channels & 3) << 6 | k >> 11; o[n + 4] = k >> 3 & 255; o[n + 5] = (k & 7) << 5 | 31; o[n + 6] = 0xFC;
            o.set(l[i].b, n + 7); n += k;
        }
        z = new OC(1, 1, RATE);
        return new Promise(function (yes, no) { var p = z.decodeAudioData(o.buffer, yes, no); if (p && p.catch) p.catch(no); });
    }
    function within(p, ms) { return Promise.race([p, new Promise(function (yes, no) { setTimeout(function () { no(new Error('late')); }, ms); })]); }
    // makes three seconds of real sound from time t on
    Track.prototype.make = function (t) {
        var self = this, i = this.find(t), f = this.f, a, b, l, from;
        if (this.busy || i >= f.length || f[i].t > t + .5 || Date.now() - this.bad < 1000) return;
        a = i; while (a > 0 && i - a < 5 && f[i].t - f[a - 1].t < .4 && f[a - 1].c === f[i].c) a--;
        b = i + 1; while (b < f.length && f[b].t - f[i].t < 3 && f[b].t - f[b - 1].t - f[b - 1].d < .05 && f[b].c === f[i].c) b++;
        l = f.slice(a, b); from = f[i].t; this.busy = true;
        within(unpack(l), 4000).then(function (z) {
            var end = l[l.length - 1].t + l[l.length - 1].d, x = new Float32Array(z.length), k, c, y;
            for (c = 0; c < z.numberOfChannels; c++) { y = z.getChannelData(c); for (k = 0; k < x.length; k++) x[k] += y[k] / z.numberOfChannels; }
            // what the unpacker leaves out, it leaves out at the beginning: so the end tells the time
            var zero = Math.round(end * RATE) - x.length, first = Math.max(zero, Math.round(from * RATE) - FADE);
            self.made.push({ at: first, x: x.slice(first - zero), from: from, to: end }); self.good = true;
            while (self.made.length > 6) self.made.shift();
        }, function () { self.bad = Date.now(); self.fails = (self.fails || 0) + 1; }).then(function () { self.busy = false; });
    };
    Track.prototype.has = function (t) { return this.made.some(function (m) { return m.from <= t + .002 && m.to > t + .07; }); };
    Track.prototype.read = function (at, o) {   // numbers from 'at' on; false when they are not there
        var l = this.made, n = o.length, any = false, i, k, m, v, w;
        for (i = 0; i < n; i++) {
            var sum = 0, all = 0;
            for (k = 0; k < l.length; k++) { m = l[k]; v = at + i - m.at; if (v < 0 || v >= m.x.length) continue; w = Math.min(1, (v + 1) / FADE, (m.x.length - v) / FADE); sum += m.x[v] * w; all += w; }
            if (all) { o[i] = sum / all; any = true; } else o[i] = 0;
        }
        return any;
    };

    // ---- MP4: whole files, or in pieces ----
    function g4(b, i) { return (b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]) >>> 0; }
    function g8(b, i) { return g4(b, i) * 4294967296 + g4(b, i + 4); }
    function name(b, i) { return String.fromCharCode(b[i], b[i + 1], b[i + 2], b[i + 3]); }
    function boxes(b, i, end, f) {
        while (i + 8 <= end) {
            var n = g4(b, i), h = 8; if (n == 1) { n = g8(b, i + 8); h = 16; } else if (n == 0) n = end - i;
            if (n < h || i + n > end) return; if (f(name(b, i + 4), i + h, i + n)) return; i += n;
        }
    }
    function inside(b, i, end, path) { var r = null; boxes(b, i, end, function (t, a, z) { if (t == path[0]) { r = path.length > 1 ? inside(b, a, z, path.slice(1)) : [a, z]; return !!r; } }); return r; }
    function config(d) {                        // what kind of AAC
        var kind = d[0] >> 3, speed = (d[0] & 7) << 1 | d[1] >> 7, ch = d[1] >> 3 & 15;
        if (kind == 5 || kind == 29) kind = 2;  // the finer half is found by the unpacker itself
        if (speed > 12 || !ch || kind < 1 || kind > 4) return null;
        return { kind: kind, speed: speed, channels: ch };
    }
    function entry(b, i, end) {                 // of the list of kinds: ours is mp4a with a note "esds"
        var r = null;
        boxes(b, i + 8, end, function (t, a, z) {
            if (t != 'mp4a') return; var v = b[a + 8] << 8 | b[a + 9], e = inside(b, a + 28 + (v == 1 ? 16 : v == 2 ? 36 : 0), z, ['esds']) || inside(b, a + 28, z, ['wave', 'esds']); if (!e) return;
            var p = e[0] + 4;
            function head() { var tag = b[p++], n = 0, k; do { k = b[p++]; n = n << 7 | k & 127; } while (k & 128); return [tag, n]; }
            while (p < e[1]) {
                var h = head();
                if (h[0] == 3) { var f = b[p + 2]; p += 3 + (f & 128 ? 2 : 0) + (f & 64 ? 1 + b[p + 3] : 0) + (f & 32 ? 2 : 0); }
                else if (h[0] == 4) p += 13;
                else if (h[0] == 5) { r = config(b.subarray(p, p + h[1])); return true; }
                else p += h[1];
            }
        });
        return r;
    }
    function moov(b, i, end) {                  // the track with sound: its number, its clock, its kind; for whole files where each frame is
        var r = null, dflt = {};
        boxes(b, i, end, function (t, a, z) {
            if (t == 'mvex') boxes(b, a, z, function (t, a) { if (t == 'trex') dflt[g4(b, a + 4)] = [g4(b, a + 12), g4(b, a + 16)]; });
            if (t != 'trak' || r) return;
            var h = inside(b, a, z, ['mdia', 'hdlr']), k = inside(b, a, z, ['tkhd']), m = inside(b, a, z, ['mdia', 'mdhd']), s = inside(b, a, z, ['mdia', 'minf', 'stbl', 'stsd']);
            if (!h || !k || !m || !s || name(b, h[0] + 8) != 'soun') return;
            r = { id: g4(b, k[0] + (b[k[0]] ? 20 : 12)), clock: g4(b, m[0] + (b[m[0]] ? 20 : 12)), c: entry(b, s[0], s[1]), stbl: inside(b, a, z, ['mdia', 'minf', 'stbl']), late: 0 };
            var l = inside(b, a, z, ['edts', 'elst']);
            if (l) { var q = l[0] + 8, v = b[l[0]], many = g4(b, l[0] + 4); if (many > 0) { var from = v ? g8(b, q + 8) : g4(b, q + 4); if (from < 0x7FFFFFFF) r.late = from / r.clock; } }
        });
        if (r) r.dflt = dflt[r.id] || [0, 0];
        return r;
    }
    function moof(b, i, end, base, tr) {        // [where in the file, size, time, length] of each frame
        var l = [];
        boxes(b, i, end, function (t, a, z) {
            if (t != 'traf') return; var h = inside(b, a, z, ['tfhd']), p, f, dur = tr.dflt[0], size = tr.dflt[1], from = base, time = 0;
            if (!h || g4(b, h[0] + 4) != tr.id) return;
            f = g4(b, h[0]) & 0xFFFFFF; p = h[0] + 8; if (f & 1) { from = g8(b, p); p += 8; } if (f & 2) p += 4; if (f & 8) { dur = g4(b, p); p += 4; } if (f & 16) size = g4(b, p);
            boxes(b, a, z, function (t, a) {
                if (t == 'tfdt') time = b[a] ? g8(b, a + 4) : g4(b, a + 4);
                if (t != 'trun') return; var f = g4(b, a) & 0xFFFFFF, n = g4(b, a + 4), p = a + 8, at = from, j, d, s;
                if (f & 1) { at = base + (g4(b, p) | 0); p += 4; } if (f & 4) p += 4;
                for (j = 0; j < n; j++) {
                    d = dur; s = size; if (f & 256) { d = g4(b, p); p += 4; } if (f & 512) { s = g4(b, p); p += 4; } if (f & 1024) p += 4; if (f & 2048) p += 4;
                    l.push([at, s, time / tr.clock - tr.late, d / tr.clock]); at += s; time += d;
                }
                from = at;
            });
        });
        return l;
    }
    // Pieces as they come, also cut in the middle of a box
    function Pieces(track) { this.track = track; this.rest = new Uint8Array(0); this.at = 0; this.tr = null; this.wait = []; this.no = false; }
    Pieces.prototype.reset = function () { this.rest = new Uint8Array(0); this.wait = []; this.at = 0; };
    Pieces.prototype.add = function (d, shift) {
        var b = new Uint8Array(this.rest.length + d.length), i = 0, n, h, t, self = this; b.set(this.rest); b.set(d, this.rest.length);
        while (i + 8 <= b.length) {
            n = g4(b, i); h = 8; if (n == 1) { if (i + 16 > b.length) break; n = g8(b, i + 8); h = 16; } if (n < h) { this.reset(); return; }
            t = name(b, i + 4); if (i + n > b.length) break;
            if (t == 'moov') { this.tr = moov(b, i + h, i + n); if (this.tr && !this.tr.c) { this.no = true; this.tr = null; } }
            else if (t == 'moof' && this.tr) this.wait = moof(b, i + h, i + n, this.at + i, this.tr);
            else if (t == 'mdat' && this.wait.length) {
                var l = [];
                this.wait.forEach(function (w) { var a = w[0] - self.at; if (a >= i && a + w[1] <= i + n && w[1]) l.push({ t: w[2] + shift, d: w[3], b: b.slice(a, a + w[1]), c: self.tr.c }); });
                this.wait = []; this.track.add(l);
            }
            i += n;
        }
        this.rest = b.slice(i); this.at += i; if (this.rest.length > 3e7) this.reset();
    };

    // ---- put: a page feeds its player ----
    var feeds = new WeakMap(), pipes = new WeakMap(), byUrl = {};
    // The iPhone has only ManagedMediaSource; what it takes over from MediaSource sits further down its chain.
    function owner(o, n) { while (o && !Object.prototype.hasOwnProperty.call(o, n)) o = Object.getPrototypeOf(o); return o; }
    ['MediaSource', 'ManagedMediaSource'].forEach(function (k) {
        var M = window[k], old, at; if (!M) return;
        try { Object.defineProperty(M, 'canConstructInDedicatedWorker', { configurable: true, value: false }); } catch (x) { }     // we do not hear what a worker does
        at = owner(M.prototype, 'addSourceBuffer');
        if (at && !at.addSourceBuffer.nk) {
            old = at.addSourceBuffer;
            at.addSourceBuffer = function (type) {
                var s = old.apply(this, arguments), t = String(type); buffers(Object.getPrototypeOf(s));
                if (/^audio\/|mp4a/i.test(t)) { var f = feeds.get(this); if (!f) feeds.set(this, f = { track: new Track(), no: false }); if (/mp4/i.test(t)) pipes.set(s, { feed: f, p: new Pieces(f.track) }); else f.no = f.odd = true; }
                return s;
            };
            at.addSourceBuffer.nk = 1;
        }
        // the sort of sound that we can read is asked for
        var can = M.isTypeSupported; if (can && !can.nk) { M.isTypeSupported = function (t) { return !/opus|vorbis|ac-3|ec-3|flac/i.test(String(t)) && can.apply(M, arguments); }; M.isTypeSupported.nk = 1; }
    });
    if (navigator.mediaCapabilities && window.MediaCapabilities) {
        var can = MediaCapabilities.prototype.decodingInfo;
        MediaCapabilities.prototype.decodingInfo = function (o) {
            if (o && o.type == 'media-source' && o.audio && /opus|vorbis|ac-3|ec-3|flac/i.test(o.audio.contentType)) return Promise.resolve({ supported: false, smooth: false, powerEfficient: false, configuration: o });
            return can.apply(this, arguments);
        };
    }
    function buffers(P) {
        if (!P) return;
        function wrap(n, f) { var at = owner(P, n), old; if (!at || at[n].nk) return; old = at[n]; at[n] = function () { try { var w = pipes.get(this); if (w) f.call(this, w, arguments); } catch (x) { } return old.apply(this, arguments); }; at[n].nk = 1; }
        wrap('appendBuffer', function (w, a) { var d = a[0]; w.p.add(d instanceof ArrayBuffer ? new Uint8Array(d) : new Uint8Array(d.buffer, d.byteOffset, d.byteLength), this.timestampOffset || 0); if (w.p.no) w.feed.no = true; });
        wrap('abort', function (w) { w.p.reset(); });
        wrap('remove', function (w, a) { w.feed.track.cut(a[0], a[1]); });
        wrap('changeType', function (w) { w.p.reset(); });
    }
    ['SourceBuffer', 'ManagedSourceBuffer'].forEach(function (k) { if (window[k]) buffers(window[k].prototype); });
    var makeUrl = URL.createObjectURL;
    URL.createObjectURL = function (o) { var u = makeUrl.apply(URL, arguments); if (o && feeds && !(o instanceof Blob)) byUrl[u] = o; return u; };

    // ---- file: a film in one file ----
    function File1(url) {
        this.url = url; this.track = new Track(); this.no = false; this.l = null; this.got = 0; this.busy = 0; var self = this, at = 0, tries = 0, again = 0;
        function look() {                       // where the film's table is: at the beginning or at the end
            bytes(url, at, at + 65536).then(function (b) {
                var i = 0, n, h, t; if (++tries > 12) throw 0;
                while (i + 16 <= b.length) {
                    n = g4(b, i); h = 8; if (n == 1) { n = g8(b, i + 8); h = 16; } t = name(b, i + 4);
                    if (!/^[a-zA-Z0-9 ]{4}$/.test(t) || n < h) throw 0;
                    if (t == 'moof') throw 0;
                    if (t == 'moov') { if (n > 3e7) throw 0; return (i + n <= b.length ? Promise.resolve(b.subarray(i, i + n)) : bytes(url, at + i, at + i + n)).then(function (m) { self.table(m, h); }); }
                    i += n;
                }
                if (at + i <= at) throw 0; at += i; look();
            }).catch(function (x) { if (x !== 0 && ++again < 4) setTimeout(look, 700 * again); else self.no = true; });
        }
        look();
    }
    File1.prototype.table = function (b, h) {
        var tr = moov(b, h, b.length), s = tr && tr.stbl, l = [], q; if (!tr || !tr.c || !s) throw 0;
        function box() { return inside(b, s[0], s[1], [].slice.call(arguments)); }
        var z = box('stsz'), c = box('stsc'), o = box('stco'), o8 = o ? null : box('co64'), d = box('stts'); if (!z || !c || !(o || o8) || !d) throw 0;
        o = o || o8;
        var one = g4(b, z[0] + 4), n = g4(b, z[0] + 8), chunks = g4(b, o[0] + 4), runs = g4(b, c[0] + 4), run = 0, i = 0, k, j, at, time = 0, dn = 0, dq = d[0] + 8, dd = 0;
        for (k = 0; k < chunks && i < n; k++) {
            while (run + 1 < runs && g4(b, c[0] + 8 + 12 * (run + 1)) <= k + 1) run++;
            at = o8 ? g8(b, o[0] + 8 + 8 * k) : g4(b, o[0] + 8 + 4 * k); q = g4(b, c[0] + 12 + 12 * run); var g = { at: at, end: at, f: [] };
            for (j = 0; j < q && i < n; j++, i++) {
                while (!dn && dq < d[1]) { dn = g4(b, dq); dd = g4(b, dq + 4); dq += 8; } dn--;
                var size = one || g4(b, z[0] + 12 + 4 * i); g.f.push([g.end, size, time / tr.clock - tr.late, dd / tr.clock]); g.end += size; time += dd;
            }
            if (g.f.length) { g.t = g.f[0][2]; g.to = time / tr.clock - tr.late; l.push(g); }
        }
        this.c = tr.c; this.l = l;
    };
    File1.prototype.need = function (t) {       // the next ten seconds
        if (!this.l || this.busy > 2) return; var self = this, i = 0, a, l, j;
        while (i < this.l.length && this.l[i].to <= t) i++;
        while (i < this.l.length && this.l[i].t < t + 10) {
            if (this.l[i].got) { i++; continue; }
            // neighbours with little between them come in one go
            l = [this.l[i]]; for (j = i + 1; j < this.l.length && !this.l[j].got && this.l[j].t < t + 12 && this.l[j].at >= l[l.length - 1].end && this.l[j].at - l[l.length - 1].end < 30000 && this.l[j].end - l[0].at < 1e6; j++) l.push(this.l[j]);
            l.forEach(function (g) { g.got = 1; }); this.busy++; a = l[0].at;
            (function (l, a) {
                bytes(self.url, a, l[l.length - 1].end).then(function (b) {
                    l.forEach(function (g) { self.track.add(g.f.map(function (f) { return { t: f[2], d: f[3], b: b.slice(f[0] - a, f[0] - a + f[1]), c: self.c }; }).filter(function (x) { return x.b.length; })); });
                    self.wrong = 0;
                }).catch(function () { setTimeout(function () { l.forEach(function (g) { g.got = 0; }); }, 1500); if (++self.wrong > 8) self.no = true; }).then(function () { self.busy--; });
            })(l, a);
            if (this.busy > 2) return;
        }
    };
    File1.prototype.wrong = 0;

    // ---- list: .m3u8 ----
    function text(b) { return new TextDecoder().decode(b); }
    function attr(l, k) { var m = new RegExp('(?:^|[:,])' + k + '=(?:"([^"]*)"|([^,]*))').exec(l); return m ? m[1] !== undefined ? m[1] : m[2] : ''; }
    function List(url, m) { this.m = m; this.track = new Track(); this.no = false; this.l = null; this.busy = 0; this.wrong = 0; this.keys = {}; this.heads = {}; this.first = {}; this.done = {}; this.open(url, 0); }
    List.prototype.open = function (url, deep) {
        var self = this;
        bytes(url, 0, 0).then(function (b) {
            var t = text(b), l = t.split(/\r?\n/), i, best = null, low = 1e12, sound = null; if (!/^\s*#EXTM3U/.test(t)) throw 0;
            for (i = 0; i < l.length; i++) {
                if (/^#EXT-X-MEDIA:/.test(l[i]) && attr(l[i], 'TYPE') == 'AUDIO' && attr(l[i], 'URI') && (!sound || attr(l[i], 'DEFAULT') == 'YES')) sound = attr(l[i], 'URI');
                if (/^#EXT-X-STREAM-INF:/.test(l[i])) { var w = +attr(l[i], 'BANDWIDTH') || 1e11; if (w < low && l[i + 1] && l[i + 1][0] != '#') { low = w; best = l[i + 1].trim(); } }
            }
            if (sound || best) { if (deep > 2) throw 0; self.open(new URL(sound || best, url).href, deep + 1); return; }
            var time = 0, d = 0, seq = 0, key = null, map = null, r = null, last = 0, o = [], from = 0, target = 6; self.live = !/#EXT-X-ENDLIST/.test(t);
            if (self.live && self.m.seekable.length) time = self.m.seekable.start(0);
            for (i = 0; i < l.length; i++) {
                var q = l[i].trim(), x;
                if ((x = /^#EXTINF:([\d.]+)/.exec(q))) d = +x[1];
                else if ((x = /^#EXT-X-MEDIA-SEQUENCE:(\d+)/.exec(q))) seq = +x[1];
                else if ((x = /^#EXT-X-TARGETDURATION:(\d+)/.exec(q))) target = +x[1];
                else if (/^#EXT-X-KEY:/.test(q)) { var how = attr(q, 'METHOD'); key = how == 'NONE' ? null : { url: new URL(attr(q, 'URI'), url).href, iv: attr(q, 'IV') }; if (key && how != 'AES-128') throw 0; }
                else if (/^#EXT-X-MAP:/.test(q)) { x = attr(q, 'BYTERANGE').split('@'); map = { url: new URL(attr(q, 'URI'), url).href, from: +x[1] || 0, to: x[0] ? (+x[1] || 0) + +x[0] : 0 }; }
                else if ((x = /^#EXT-X-BYTERANGE:(\d+)(?:@(\d+))?/.exec(q))) { from = x[2] !== undefined ? +x[2] : last; r = [from, from + +x[1]]; last = r[1]; }
                else if (q && q[0] != '#') { o.push({ url: new URL(q, url).href, t: time, d: d, key: key, seq: seq++, map: map, r: r || [0, 0] }); time += d; r = null; }
            }
            self.l = o; if (self.live) setTimeout(function () { if (self.m.isConnected && !self.no) self.open(url, 3); }, target * 700);
        }).catch(function (x) { if (self.l && ++self.wrong < 8) setTimeout(function () { self.open(url, 3); }, 3000); else if (!self.l) { if (x !== 0 && ++self.wrong < 5) setTimeout(function () { self.open(url, deep); }, 700 * self.wrong); else self.no = true; } });
    };
    List.prototype.need = function (t) {
        if (!this.l) return; var self = this;
        this.l.some(function (g) {
            if (g.t + g.d <= t || g.t > t + 12 || self.done[g.seq] || self.busy > 1) return false;
            self.done[g.seq] = 1; self.busy++;
            var key = g.key && (self.keys[g.key.url] = self.keys[g.key.url] || bytes(g.key.url, 0, 0).then(function (b) { return crypto.subtle.importKey('raw', b, 'AES-CBC', false, ['decrypt']); }));
            Promise.all([bytes(g.url, g.r[0], g.r[1]), key, g.map && (self.heads[g.map.url + g.map.from] = self.heads[g.map.url + g.map.from] || bytes(g.map.url, g.map.from, g.map.to))]).then(function (a) {
                if (!a[1]) return a; var iv = new Uint8Array(16), i, h = g.key.iv.replace(/^0x/i, '').padStart(32, '0');
                if (g.key.iv) for (i = 0; i < 16; i++) iv[i] = parseInt(h.substr(2 * i, 2), 16); else for (i = 0; i < 4; i++) iv[15 - i] = g.seq >>> 8 * i & 255;
                return crypto.subtle.decrypt({ name: 'AES-CBC', iv: iv }, a[1], a[0]).then(function (b) { return [new Uint8Array(b), null, a[2]]; });
            }).then(function (a) { self.take(a[0], a[2], g); self.wrong = 0; })
                .catch(function () { setTimeout(function () { self.done[g.seq] = 0; }, 1500); if (++self.wrong > 8) self.no = true; }).then(function () { self.busy--; });
            return self.busy > 1;
        });
    };
    List.prototype.take = function (b, head, g) {
        var l = [], self = this, p, base;
        if (head) {                             // in MP4 pieces: their own clock begins somewhere, the list says where that is
            p = new Pieces({ add: function (x) { l = l.concat(x); } }); p.add(head, 0); p.add(b, 0); if (!l.length) { if (p.no) this.no = true; return; }
            if (this.zero === undefined) this.zero = l[0].t - g.t < 1 && l[0].t - g.t > -1 ? 0 : l[0].t - g.t; base = -this.zero;
            if (Math.abs(l[0].t + base - g.t) > 1) base = g.t - l[0].t;
            l.forEach(function (f) { f.t += base; });
        } else l = b[0] == 0x47 ? stream(b, g.t) : packed(b, 0, b.length, g.t);
        if (!l.length && !this.track.f.length && ++this.none > 3) this.no = true;
        self.track.add(l);
    };
    List.prototype.none = 0;
    var SPEEDS = [96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350];
    function packed(b, i, end, t) {             // frames that each have a head
        var l = [], c = null, n, k;
        if (b[i] == 73 && b[i + 1] == 68 && b[i + 2] == 51) i += 10 + (b[i + 6] << 21 | b[i + 7] << 14 | b[i + 8] << 7 | b[i + 9]);
        while (i + 7 < end) {
            if (b[i] != 0xFF || (b[i + 1] & 0xF6) != 0xF0) { i++; continue; }
            n = (b[i + 3] & 3) << 11 | b[i + 4] << 3 | b[i + 5] >> 5; k = b[i + 1] & 1 ? 7 : 9; if (n < k || i + n > end) { i++; continue; }
            if (!c) c = same({ kind: (b[i + 2] >> 6) + 1, speed: b[i + 2] >> 2 & 15, channels: (b[i + 2] & 1) << 2 | b[i + 3] >> 6 }); if (!c.channels || c.speed > 12) return [];
            l.push({ t: t, d: 1024 / SPEEDS[c.speed], b: b.slice(i + k, i + n), c: c }); t += 1024 / SPEEDS[c.speed]; i += n;
        }
        return l;
    }
    var kinds = {}; function same(c) { var k = c.kind + '/' + c.speed + '/' + c.channels; return kinds[k] = kinds[k] || c; }
    function stream(b, t) {                     // MPEG-TS
        var i, p, pid, pmt = -1, snd = -1, vid = -1, parts = [], n = 0, at = null, first = null, o;
        function pts(p) { return ((b[p] >> 1 & 7) * 1073741824 + (b[p + 1] << 22 | (b[p + 2] >> 1) << 15 | b[p + 3] << 7 | b[p + 4] >> 1)) / 90000; }
        for (i = 0; i + 188 <= b.length; i += 188) {
            if (b[i] != 0x47) { i -= 187; continue; }
            pid = (b[i + 1] & 31) << 8 | b[i + 2]; p = i + 4; if (b[i + 3] & 32) p += 1 + b[p]; if (!(b[i + 3] & 16) || p >= i + 188) continue; var start = b[i + 1] & 64;
            if (pid == 0 && start) { p += 1 + b[p]; pmt = (b[p + 10] & 31) << 8 | b[p + 11]; }
            else if (pid == pmt && start) {
                p += 1 + b[p]; var end = p + 3 + ((b[p + 1] & 15) << 8 | b[p + 2]) - 4, q = p + 12 + ((b[p + 10] & 15) << 8 | b[p + 11]);
                for (; q < end; q += 5 + ((b[q + 3] & 15) << 8 | b[q + 4])) { var e = (b[q + 1] & 31) << 8 | b[q + 2]; if (b[q] == 0x0F && snd < 0) snd = e; else if ((b[q] == 0x1B || b[q] == 0x24) && vid < 0) vid = e; }
            } else if (pid == snd || pid == vid) {
                if (start && b[p] == 0 && b[p + 1] == 0 && b[p + 2] == 1) { if (b[p + 7] & 128) { var v = pts(p + 9); if (first === null || v < first) first = v; if (pid == snd && at === null) at = v; } p += 9 + b[p + 8]; }
                if (pid == snd && p < i + 188) { parts.push(b.subarray(p, i + 188)); n += i + 188 - p; }
            }
        }
        if (!n) return []; o = new Uint8Array(n); n = 0; parts.forEach(function (x) { o.set(x, n); n += x.length; });
        return packed(o, 0, n, t + (at !== null && first !== null && at - first < 1 ? at - first : 0));
    }

    // ---- the players of the page ----
    var all = [], loose = [];
    function same_place(u) { return /^(blob|data|file):/.test(u) || new URL(u, location.href).origin == location.origin; }
    function hush(o, on) {                      // the iPhone itself is silent; the page does not notice
        var m = o.m; if (o.hushed == on) return; o.hushed = on;
        if (on) {
            o.want = MUTED.get.call(m);
            Object.defineProperty(m, 'muted', { configurable: true, get: function () { return o.want; }, set: function (v) { o.want = !!v; try { m.dispatchEvent(new Event('volumechange')); } catch (x) { } } });
            MUTED.set.call(m, true);
        } else { delete m.muted; MUTED.set.call(m, o.want); }
    }
    function loud() { owns.forEach(function (w) { w.own.gain.value = there ? 0 : 1; }); all.forEach(function (o) { if (!o.node || o.stream) hush(o, there); }); }
    function begin(m) {                         // which way for this player
        var o = { m: m, src: m.currentSrc || m.src, obj: m.srcObject, reader: null, node: null }, s = o.obj, u = o.src;
        if (window.MediaStream && s instanceof MediaStream) return o;
        var ms = s && (feeds.has(s) || ['MediaSource', 'ManagedMediaSource'].some(function (k) { return window[k] && s instanceof window[k]; })) ? s : byUrl[u];
        if (ms) { o.reader = feeds.get(ms); if (!o.reader) { var none = { track: new Track() }; o.reader = none; o.ms = ms; } }
        else if (/^https?:/.test(u)) { if (/\.m3u8(\?|#|$)|\/hls_|mpegurl/i.test(u)) o.reader = new List(u, m); else if (!/\.(mp3|ogg|opus|wav|flac|aac)(\?|#|$)/i.test(u) || !same_place(u)) o.reader = new File1(u); }
        return o;
    }
    function hear(o) {                          // listen to the player itself
        if (o.node || o.no) return;
        try {
            if (o.obj && window.MediaStream && o.obj instanceof MediaStream) {
                if (!o.obj.getAudioTracks().length) return; o.node = context().createMediaStreamSource(o.obj); o.stream = true; hush(o, there);
            } else { if (o.src && !same_place(o.src) && !o.m.crossOrigin) { o.no = true; tell('nosound', 'F'); return; } o.node = context().createMediaElementSource(o.m); }
            var w = wayOf(mine); if (o.stream) { w.live++; realConnect.call(o.node, w.taker); } else { realConnect.call(o.node, w.taker); realConnect.call(o.node, w.own); }
        } catch (x) { o.no = true; }
    }
    function unhear(o) { if (o.node && o.stream) { try { realDisconnect.call(o.node); } catch (x) { } o.node = null; wayOf(mine).live--; hush(o, false); o.stream = false; } }
    var fromMedia = AC.prototype.createMediaElementSource || (window.BaseAudioContext && BaseAudioContext.prototype.createMediaElementSource), others = new WeakSet();
    if (AC.prototype.createMediaElementSource) AC.prototype.createMediaElementSource = function (m) { if (this !== mine) others.add(m); return fromMedia.apply(this, arguments); };       // it comes out of the page's own context
    function look() {
        var active = false, l = [].slice.call(document.querySelectorAll('video,audio')); loose.forEach(function (m) { if (l.indexOf(m) < 0) l.push(m); });
        all = all.filter(function (o) {
            var m = o.m, stays = l.indexOf(m) >= 0 && (m.currentSrc || m.src) == o.src && m.srcObject === o.obj; if (stays) return true;
            if (o.source) o.source.end(); unhear(o); hush(o, false); if (o.node) held.set(m, o.node); return false;
        });
        l.forEach(function (m) {
            var o = all.filter(function (a) { return a.m === m; })[0], plays = !m.paused && !m.ended && m.readyState > 1;
            if (plays) louder(m, o);
            if (others.has(m) || !o && (!plays || m.muted || !m.volume)) return;
            if (!o) { o = begin(m); if (held.has(m)) { o.node = held.get(m); o.reader = null; } o.since = Date.now(); o.fresh = lost.get(m) || 0; all.push(o); if (o.reader) hush(o, there); }
            if (o.ms && feeds.has(o.ms)) { o.reader = feeds.get(o.ms); o.ms = null; }
            if (!plays || !o.node && (m.muted || !m.volume)) { if (o.source) { o.source.end(); o.source = null; } o.pos = null; o.late = 0; o.since = Date.now(); if (o.stream) unhear(o); return; }
            active = true;
            if (o.reader && !o.reader.no) ahead(o); else {
                if (o.reader && (o.obj || byUrl[o.src])) { if (!o.no) { o.no = true; if (o.fresh > 1) tell('nosound', 'M' + (o.reader.track.f.length ? ' unreadable' : ' nothing')); } } else hear(o);
                if (o.node) context();
                if (o.node && !o.stream) hush(o, false); else if (o.no) hush(o, there);
            }
            missed(o);
        });
        if (active) restAt = Date.now(); else if (mine && mine.state == 'running' && Date.now() - restAt > 5000) mine.suspend().catch(function () { });
        return active;
    }
    // A film plays but nothing of its sound came out for a while: everything about it is made anew, and if that does not
    // help the page is loaded again, once, and goes on at the same place.
    var lost = new WeakMap(), restAt = 0;
    function missed(o) {
        var m = o.m, n = Date.now(); if (!there || o.stream || !o.reader || m.seeking || m.audioTracks && !m.audioTracks.length) { o.since = n; return; }
        if (!o.reader.no && o.source && n - o.source.at < 1500) { o.since = n; lost.delete(m); return; }
        if (n - o.since < (o.reader.no ? 1500 : 6000)) return;
        o.fresh++; lost.set(m, o.fresh); o.since = n;
        if (o.fresh < 4) {
            if (o.source) o.source.end(); hush(o, false); all = all.filter(function (a) { return a !== o; }); if (o.node) held.set(m, o.node);
            if (o.obj || byUrl[o.src]) { var f = feeds.get(o.obj) || feeds.get(byUrl[o.src]); if (f && !f.odd) { f.no = false; f.track.busy = false; } }
        } else if (o.fresh == 4 && (o.obj || byUrl[o.src] || o.no) && top === self && m.videoWidth && !/whatsapp/.test(location.host)) {
            try { var k = JSON.parse(sessionStorage.getItem('nkAgain') || '[]'); if (k[0] == location.href) return; sessionStorage.setItem('nkAgain', JSON.stringify([location.href, m.currentTime, n])); tell('again', ''); location.reload(); } catch (x) { }
        }
    }
    var back = null; try { back = JSON.parse(sessionStorage.getItem('nkAgain') || 'null'); if (back && Date.now() - back[2] > 30000) back = null; } catch (x) { }
    // Films that begin without sound: YouTube does that by itself; elsewhere only when somebody has just pressed play on the Nokia
    var pressed = 0, spoken = '';
    addEventListener('mousedown', function () { pressed = Date.now(); }, true);
    function louder(m, o) {
        if (!there || !(m instanceof HTMLVideoElement)) return;
        if (back && back[0] == location.href && m.duration > back[1] + 5) { m.currentTime = back[1]; back = null; }
        var mute = o && o.hushed ? o.want : m.muted; if (!mute && m.volume) return;
        if (/(^|\.)youtube\.com$/.test(location.host) && /^\/(watch|shorts|embed)/.test(location.pathname)) {
            var u = location.pathname + location.search; if (spoken === u && Date.now() - louder.at > 12000) return; if (spoken !== u) { spoken = u; louder.at = Date.now(); }
            var p = document.getElementById('movie_player'); try { if (p && p.unMute) { p.unMute(); if (p.getVolume && p.getVolume() < 20) p.setVolume(100); } } catch (x) { }
            m.muted = false; if (!m.volume) m.volume = 1;
        } else if (Date.now() - pressed < 4000 && m.clientWidth > 150 && m !== louder.did) { louder.did = m; m.muted = false; if (!m.volume) m.volume = 1; }
    }
    var held = new WeakMap();                   // a player can be listened to only by one node, for good
    function ahead(o) {
        var m = o.m, r = o.reader, t = m.currentTime + AHEAD * m.playbackRate, k = m.playbackRate, a, x, i, f;
        if (r.need) r.need(m.currentTime); r.track.spare(m.currentTime);
        if (o.pos === null || o.pos === undefined || Math.abs(o.pos - t) > .35) { o.pos = t; }
        if (!r.track.has(o.pos)) r.track.make(o.pos); else if (!r.track.has(o.pos + 1)) r.track.make(o.pos + 1);
        hush(o, there);
        if (!o.source) o.source = new Source('>');
        while (o.pos < t) {
            a = new Float32Array(N);
            if (k == 1) f = r.track.read(Math.round(o.pos * RATE), a);
            else { x = new Float32Array(Math.ceil(N * k) + 2); f = r.track.read(Math.round(o.pos * RATE), x); for (i = 0; i < N; i++) { var p = i * k, q = Math.floor(p); a[i] = x[q] + (x[q + 1] - x[q]) * (p - q); } }
            if (f) { o.late = 0; o.source.put(a); } else if (!o.late) o.late = Date.now(); else if (Date.now() - o.late > 9000 && !r.track.good && m.duration > 10) { r.no = true; return; }
            o.pos += N * k / RATE;
        }
    }
    P.play = function () { if (!document.contains(this) && loose.indexOf(this) < 0) { loose.push(this); if (loose.length > 40) loose = loose.filter(function (a) { return a === this || !a.paused; }, this); } return realPlay.apply(this, arguments); };
    Object.defineProperty(window, 'nkRest', { value: function () { var n = 0; [].slice.call(document.querySelectorAll('video,audio')).concat(loose).forEach(function (m) { if (!m.paused && !(m.srcObject && window.MediaStream && m.srcObject instanceof MediaStream)) { m.pause(); n++; } }); [].forEach.call(document.querySelectorAll('iframe'), function (f) { try { f.contentWindow.postMessage({ nks: 'rest' }, '*'); } catch (x) { } }); return n; } });
    addEventListener('message', function (e) { if (e.data && e.data.nks == 'rest' && e.source === parent && top !== self) { e.stopImmediatePropagation(); window.nkRest(); } }, true);
    Object.defineProperty(window, 'nkBytes', { value: bytes });

    // ---- a quiet tone, so that the iPhone lets this page go on for a minute while somebody is in WhatsApp ----
    var tone = null;
    Object.defineProperty(window, 'nkAwake', { value: function (on) {
        if (!on) { if (tone) tone.pause(); tone = null; return Promise.resolve(''); }
        if (tone && !tone.paused) return Promise.resolve('on');
        var n = 16000, b = new Uint8Array(44 + 2 * n), d = new DataView(b.buffer), i, s = '';
        'RIFF....WAVEfmt '.split('').forEach(function (c, k) { b[k] = c.charCodeAt(0); }); d.setUint32(4, 36 + 2 * n, true); d.setUint32(16, 16, true); d.setUint16(20, 1, true); d.setUint16(22, 1, true); d.setUint32(24, 8000, true); d.setUint32(28, 16000, true); d.setUint16(32, 2, true); d.setUint16(34, 16, true);
        'data'.split('').forEach(function (c, k) { b[36 + k] = c.charCodeAt(0); }); d.setUint32(40, 2 * n, true); for (i = 0; i < n; i++) d.setInt16(44 + 2 * i, 130 * Math.sin(2 * Math.PI * 220 * i / 8000), true);
        for (i = 0; i < b.length; i++) s += String.fromCharCode(b[i]);
        function go(u) { var a = new Audio(); a.loop = true; a.src = u; return realPlay.call(a).then(function () { tone = a; return 'on'; }); }
        return go(makeUrl.call(URL, new Blob([b], { type: 'audio/wav' }))).catch(function () { return go('data:audio/wav;base64,' + btoa(s)); }).catch(function (x) { return 'no: ' + (x && x.name || x); });
    } });
    addEventListener('playing', look, true);
    // without anything that plays it looks less often: that spares the battery
    (function again() { var on = true; try { on = look(); } catch (x) { } setTimeout(again, on ? 60 : 400); })();
})();
