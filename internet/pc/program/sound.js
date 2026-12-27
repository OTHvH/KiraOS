// Takes the sound of the videos and players in a page: 16000 numbers a second, one channel,
// handed to the program in pieces of 64 ms. The page itself notices nothing.
(function () {
    var context, taker, quiet = 99, all = [], loose = [], other = new WeakSet();
    function piece(e) {
        var a = e.inputBuffer.getChannelData(0), b = new Uint8Array(a.length * 2), top = 0, i, v, t = '';
        for (i = 0; i < a.length; i++) {
            v = Math.max(-32768, Math.min(32767, Math.round(a[i] * 32767)));
            if (v > top) top = v;
            b[2 * i] = v & 255; b[2 * i + 1] = v >> 8 & 255;
        }
        quiet = top > 40 ? 0 : quiet + 1;
        if (quiet > 90) return;                 // six seconds of silence: nothing to send
        for (i = 0; i < b.length; i++) t += String.fromCharCode(b[i]);
        phoneSound((all.some(function (o) { return o.node && o.from.srcObject; }) ? '!' : '') + btoa(t));     // ! = live, as in a call
    }
    function look() {
        var l = [].slice.call(document.querySelectorAll('video,audio')), i, m, s, t, o;
        loose.forEach(function (a) { if (l.indexOf(a) < 0) l.push(a); });
        for (i = 0; i < l.length; i++) {
            m = l[i];
            for (o = null, s = 0; s < all.length; s++) if (all[s].from === m) o = all[s];
            if (other.has(m) || m.paused || m.ended || m.muted || !m.volume || m.readyState < 2) { if (o && o.node) { o.node.disconnect(); o.node = o.track = null; } continue; }
            if (!o) {
                try { o = { from: m, stream: m.srcObject || m.captureStream() }; } catch (x) { o = { from: m }; }
                all.push(o);
            }
            t = o.stream && o.stream.getAudioTracks().filter(function (a) { return a.readyState === 'live'; })[0];
            if (!t || t === o.track) continue;
            if (!context) {
                context = new AudioContext({ sampleRate: 16000 });
                taker = context.createScriptProcessor(1024, 1, 1); taker.onaudioprocess = piece; taker.connect(context.destination);
            }
            if (context.state !== 'running') context.resume();
            if (o.node) o.node.disconnect();
            o.track = t; o.node = context.createMediaStreamSource(new MediaStream([t])); o.node.connect(taker);
        }
        all = all.filter(function (a) { return a.from.isConnected || a.node && !a.from.paused; });
    }
    // players outside the page, see play.js
    document.addEventListener('nkMedia', function (e) {
        var m = e.relatedTarget; if (!(m instanceof HTMLMediaElement)) return;
        if (loose.indexOf(m) < 0) { loose.push(m); m.addEventListener('playing', look); }
        if (loose.length > 40) loose = loose.filter(function (a) { return a === m || !a.paused; });
    });
    document.addEventListener('nkOther', function (e) { if (e.relatedTarget) other.add(e.relatedTarget); });
    addEventListener('playing', look, true);
    setInterval(look, 400);
})();
