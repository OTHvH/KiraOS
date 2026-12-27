// In the page itself: players that are not part of the page (WhatsApp's voice messages, music pages) and
// sound that a page makes by itself are shown to sound.js, which hears only what it is shown.
(function () {
    var P = HTMLMediaElement.prototype, play = P.play, N = window.AudioNode && AudioNode.prototype;
    function show(what, m) { try { document.dispatchEvent(new MouseEvent(what, { relatedTarget: m })); } catch (x) { } }
    P.play = function () { if (!document.contains(this)) show('nkMedia', this); return play.apply(this, arguments); };
    if (!N) return;
    var on = N.connect, off = N.disconnect, outs = new WeakMap();
    function real(d) { return d instanceof AudioDestinationNode && !(d.context instanceof OfflineAudioContext); }
    N.connect = function (d) {
        var r = on.apply(this, arguments);
        if (real(d)) try {
            var o = outs.get(d);
            if (!o) {
                o = d.context.createMediaStreamDestination(); outs.set(d, o);
                var m = new Audio(); m.srcObject = o.stream; show('nkMedia', m); play.call(m).catch(function () { });
            }
            on.call(this, o, arguments[1] || 0);
        } catch (x) { }
        return r;
    };
    N.disconnect = function (d) {
        if (real(d) && outs.has(d)) try { off.call(this, outs.get(d)); } catch (x) { }
        return off.apply(this, arguments);
    };
    var from = AudioContext.prototype.createMediaElementSource;
    AudioContext.prototype.createMediaElementSource = function (m) { show('nkOther', m); return from.apply(this, arguments); };     // it comes out above
})();
