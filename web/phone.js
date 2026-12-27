/* The phone around the apps: card, keys, clock, saves and the way from screen to screen.
 * On the real phone, phone/system/system.c does this inside the phone's own software.
 *
 * Every app starts in a fresh copy of the WebAssembly module, as on the phone, where it
 * is loaded anew from the card. When an app waits, Asyncify (made by build/build.py)
 * folds up its stack, the browser gets its turn, and the app goes on where it was. */
'use strict';
(() => {
const KEYS = { UP: 0, RIGHT: 1, DOWN: 2, LEFT: 3, OK: 4, LSOFT: 5, RSOFT: 6, MENU: 7, BACK: 8, CALL: 9, END: 10,
	VOLUP: 11, VOLDOWN: 12, SIDE: 13, STAR: 26, HASH: 27 };
for (let i = 0; i < 10; i++) KEYS[i] = 16 + i;
const FOREVER = 0xFFFFFFFF, KEY_OR_SECOND = 0xFFFFFFFE, OWN = 0xFFFFFFFF;
/* places in home_state, see H_ in phone/nk.h */
const H = { OPEN: 0, FAILED: 1, STARTED: 2, CHOSEN: 3, LOOK: 4, RECENT: 5, PHONE: 6, MODE: 7, BACK: 8, LEFT: 9, MENU: 10,
	PIN: 11 + 6 + 1 + 40, UNLOCK: 12 + 6 + 1 + 40, COUNT: 15 + 6 + 1 + 40 };

const $ = id => document.getElementById(id);
const say = t => { $('state').textContent = t; };
const bytes = b64 => Uint8Array.from(atob(b64), c => c.charCodeAt(0));
const unpack = async b64 => new Uint8Array(await new Response(
	new Blob([bytes(b64)]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());

/* ---- What stays between visits ---- */

const store = {
	get(k) { try { return localStorage.getItem('kiraos ' + k); } catch { return null; } },
	set(k, v) { try { localStorage.setItem('kiraos ' + k, v); } catch { memory[k] = v; } },
};
const memory = {};
const kept = k => store.get(k) ?? memory[k] ?? null;
const text = u8 => btoa(String.fromCharCode(...u8));

/* ---- The card ---- */

const files = [], folders = ['APPS', ''];               /* a folder's number is its place here */
const loading = {};

function addFile(path, size, data, js) {
	const cut = path.lastIndexOf('/'), [name, ext] = path.slice(cut + 1).split('.');
	const f = { folder: cut < 0 ? '' : path.slice(0, cut), name: name.slice(0, 8).padEnd(8), ext, size, data, js };
	files.push(f);
	return f;
}
const pathOf = f => (f.folder ? f.folder + '/' : '') + f.name.trimEnd() + '.' + f.ext;
const fileAt = path => files.find(f => pathOf(f) === path);
const folderNumber = path => {
	const n = folders.indexOf(path);
	return n < 0 ? folders.push(path) - 1 : n;
};
const letters = ext => ext.charCodeAt(0) | ext.charCodeAt(1) << 8 | (ext.length > 2 ? ext.charCodeAt(2) : 32) << 16;

window.KIRA_FILE = async (path, b64) => {               /* the files in card/ call this */
	const f = fileAt(path);
	f.data = await unpack(b64);
	delete loading[path];
	if (!Object.keys(loading).length) say('');
};
function fetchFile(f) {
	const path = pathOf(f);
	if (loading[path]) return;
	loading[path] = 1;
	say('Loading ' + path + ' …');
	const s = document.createElement('script');
	s.src = 'card/' + f.js;
	s.onerror = () => { f.data = new Uint8Array(0); delete loading[path]; say('Could not load ' + path); };
	document.head.append(s);
}

/* The Game Boy player's file with room for 32 games. Only what it writes is kept. */
const SAVES = 32 * 2 * 104 * 512;
function gameSaves() {
	const d = new Uint8Array(SAVES), v = new DataView(d.buffer);
	for (let i = 0; i < 64; i++) {
		d.set([78, 75, 71, 66], i * 104 * 512);         /* NKGB and its number */
		v.setUint32(i * 104 * 512 + 4, i, true);
	}
	const old = JSON.parse(kept('gameboy') || '{}');
	for (const s in old) d.set(bytes(old[s]), s * 512);
	return d;
}
let changedSaves = null;
function keepGameSaves(f, at, n) {
	if (!changedSaves) {
		changedSaves = JSON.parse(kept('gameboy') || '{}');
		setTimeout(() => { store.set('gameboy', JSON.stringify(changedSaves)); changedSaves = null; }, 800);
	}
	for (let s = at >> 9; s << 9 < at + n; s++) changedSaves[s] = text(f.data.subarray(s << 9, (s + 1) << 9));
}

/* ---- Keys ---- */

let queue = [], held = 0, wake = null;
function press(k) {
	if (queue.length > 7) queue.shift();
	queue.push(k);
	held |= 1 << k;
	if (wake) wake();
}
const release = k => { held &= ~(1 << k); };

const channel = new MessageChannel(), turns = [];
channel.port1.onmessage = () => turns.shift()();
const turn = () => new Promise(r => { turns.push(r); channel.port2.postMessage(0); });
const sleep = ms => new Promise(r => setTimeout(r, ms));
const keyOr = ms => new Promise(r => {
	const t = ms ? setTimeout(done, ms) : 0;
	function done() { clearTimeout(t); if (wake === done) wake = null; r(); }
	if (queue.length) done(); else wake = done;
});

async function pause(ms) {
	if (ms === FOREVER) return keyOr(0);
	if (ms === KEY_OR_SECOND) return keyOr(1000);
	const end = performance.now() + ms;
	if (ms >= 5) return sleep(ms);
	do await turn(); while (performance.now() < end);
}

/* ---- One copy of the module ---- */

const DECODER = new TextDecoder('latin1');
const started = performance.now();
let state = new Uint16Array(H.COUNT), clip = new Uint8Array(120), about = ['', ''], serial = 0;
const colours = new Uint32Array(65536);
for (let c = 0; c < 65536; c++) {
	const r = c >> 11, g = c >> 5 & 63, b = c & 31;
	colours[c] = 0xFF000000 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2);
}

class Machine {
	static async make() {
		const m = new Machine();
		m.handles = [];
		m.x = (await WebAssembly.instantiate(Machine.module, { env: m.world() })).exports;
		const page = m.x.memory.grow(4);                /* room for a folded stack */
		m.fold = page << 16;
		m.view().setUint32(m.fold, m.fold + 8, true);
		m.view().setUint32(m.fold + 4, m.fold + (4 << 16), true);
		m.u8().set(new Uint8Array(state.buffer), m.x.home_state());
		m.u8().set(clip, m.x.clip());
		m.x.set_battery(battery.bars, 4);
		return m;
	}
	u8() { return this.bytes && this.bytes.buffer === this.x.memory.buffer ? this.bytes : this.bytes = new Uint8Array(this.x.memory.buffer); }
	view() { return new DataView(this.x.memory.buffer); }
	string(at, n) { const b = this.u8().subarray(at, at + n), e = b.indexOf(0); return DECODER.decode(e < 0 ? b : b.subarray(0, e)); }
	wide(at) {                                      /* E:\APPS\X.JPG as APPS/X.JPG */
		let t = '';
		for (const v = this.view(); v.getUint16(at, true); at += 2) t += String.fromCharCode(v.getUint16(at, true));
		return t.slice(3).replaceAll('\\', '/').toUpperCase();
	}

	/* Runs one of its functions to the end, with all its pauses */
	async call(name, ...args) {
		const x = this.x;
		let r = x[name](...args);
		while (x.asyncify_get_state() === 1) {
			x.asyncify_stop_unwind();
			if (this.dead) return new Promise(() => {});
			if (this.onpause) this.onpause();
			await pause(this.wants);
			if (this.dead) return new Promise(() => {});
			x.asyncify_start_rewind(this.fold);
			r = x[name](...args);
		}
		return r;
	}
	/* What the next app has to know */
	finish() {
		state = new Uint16Array(this.u8().slice(this.x.home_state(), this.x.home_state() + H.COUNT * 2).buffer);
		clip = this.u8().slice(this.x.clip(), this.x.clip() + 120);
	}

	world() {
		const m = this;
		const slot = (run, n) => (n >>> 0) === OWN ? 'save ' + m.string(run, 8).trimEnd() : 'record ' + n;
		const open = h => m.handles[h - 1];
		return {
			pause(ms) {
				if (m.x.asyncify_get_state() === 2) return m.x.asyncify_stop_rewind();
				m.wants = ms >>> 0;
				m.view().setUint32(m.fold, m.fold + 8, true);
				m.x.asyncify_start_unwind(m.fold);
			},
			ms: () => performance.now() - started + 60000 >>> 0,
			clock(to) {
				const d = new Date(), v = m.view();
				[d.getHours() * 60 + d.getMinutes(), d.getFullYear() - 2000, d.getMonth() + 1, d.getDate()]
					.forEach((x, i) => v.setUint32(to + 4 * i, x, true));
			},
			key: () => m.deaf || !queue.length ? -1 : queue.shift(),
			held: () => m.deaf ? 0 : held,
			folder(up, name) {
				const n = m.string(name, 8).trimEnd();
				return folderNumber((folders[up] ? folders[up] + '/' : '') + n);
			},
			list(to, folder, ext, index) {
				const here = folders[folder];
				let name, cluster, size = 0;
				if (ext) {
					const f = files.filter(f => f.folder === here && letters(f.ext) === ext)[index];
					if (!f) return 0;
					name = f.name;
					size = f.size;
					cluster = (0x80000000 | folder << 24 | ext) >>> 0;
				} else {
					const inside = [...new Set(files.map(f => f.folder).filter(p => p !== here && p.startsWith(here ? here + '/' : ''))
						.map(p => p.slice(here ? here.length + 1 : 0).split('/')[0]))].filter(Boolean);
					if (index >= inside.length) return 0;
					name = inside[index].slice(0, 8).padEnd(8);
					cluster = folderNumber((here ? here + '/' : '') + inside[index]);
				}
				const v = m.view();
				[cluster, 0, size, size].forEach((x, i) => v.setUint32(to + 4 * i, x, true));
				for (let i = 0; i < 9; i++) v.setUint8(to + 16 + i, i < 8 ? name.charCodeAt(i) : 0);
				return 1;
			},
			block(cluster, name, n, to) {
				const here = folders[cluster >>> 24 & 127], ext = cluster & 0xFFFFFF, want = m.string(name, 8);
				if (m.last && m.last.name === want && m.last.folder === here && letters(m.last.ext) === ext && files.includes(m.last)) ;
				else m.last = files.find(f => f.folder === here && f.name === want && letters(f.ext) === ext);
				const f = m.last;
				if (!f) return 0;
				if (!f.data) { fetchFile(f); return -1; }
				const part = f.data.subarray(n * 512, n * 512 + 512);
				if (!part.length) return 0;
				const u = m.u8();
				u.set(part, to);
				u.fill(0, to + part.length, to + 512);
				return 1;
			},
			load(run, n, to, size) {
				const old = kept(slot(run, n));
				if (n >>> 0 !== OWN && old === null) { m.u8().fill(0, to, to + size); return 1; }
				if (old === null) return 0;
				const d = bytes(old);
				if (n >>> 0 === OWN && d.length !== size) return 0;
				m.u8().set(d.subarray(0, size), to);
				return 1;
			},
			save(run, n, from, size) { store.set(slot(run, n), text(m.u8().slice(from, from + size))); return 1; },
			open(path, how) {
				const p = m.wide(path);
				let f = fileAt(p);
				if (how & 0x20000) {
					if (f) { f.data = new Uint8Array(0); f.size = 0; }
					else f = addFile(p, 0, new Uint8Array(0));
				}
				return f ? m.handles.push({ f, at: 0 }) : -1;
			},
			shut: () => 0,
			seek: (h, at) => open(h).at = at,
			read(h, to, n, done) {
				const o = open(h), part = o.f.data.subarray(o.at, o.at + n);
				m.u8().set(part, to);
				o.at += part.length;
				m.view().setUint32(done, part.length, true);
				return 0;
			},
			write(h, from, n, done) {
				const o = open(h), f = o.f;
				if (o.at + n > f.size) {
					const more = new Uint8Array(o.at + n);
					more.set(f.data);
					f.data = more;
					f.size = more.length;
				}
				f.data.set(m.u8().subarray(from, from + n), o.at);
				if (f.ext === 'GBS') keepGameSaves(f, o.at, n);
				o.at += n;
				m.view().setUint32(done, n, true);
				return 0;
			},
			rename(from, to) {
				const f = fileAt(m.wide(from)), p = m.wide(to);
				if (!f || fileAt(p)) return -1;
				files.splice(files.indexOf(f), 1);
				addFile(p, f.size, f.data);
				return 0;
			},
			delete(path) {
				const f = fileAt(m.wide(path));
				return f ? (files.splice(files.indexOf(f), 1), 0) : -1;
			},
			about(title, to, room) {
				const put = (t, at, n) => { const u = m.u8(); [...t.slice(0, n - 1)].forEach((c, i) => { u[at + i] = c.charCodeAt(0); }); u[at + Math.min(t.length, n - 1)] = 0; };
				put(about[0], title, 32);
				put(about[1], to, room);
				return 1;
			},
		};
	}
}

/* ---- The two screens ---- */

function canvas(id, w, h) {
	const c = $(id).getContext('2d'), image = c.createImageData(w, h), out = new Uint32Array(image.data.buffer);
	return (m, at) => {
		const from = new Uint16Array(m.x.memory.buffer, at, w * h);
		for (let i = 0; i < out.length; i++) out[i] = colours[from[i]];
		c.putImageData(image, 0, 0);
	};
}
const showMain = canvas('screen', 240, 320), showBack = canvas('back', 128, 128);
const paint = m => showMain(m, m.x.main_picture());

/* ---- From screen to screen ---- */

const battery = { bars: 4 };
if (navigator.getBattery) navigator.getBattery().then(b => {
	const read = () => { battery.bars = Math.min(4, Math.ceil(b.level * 4)); };
	read();
	b.onlevelchange = read;
}).catch(() => {});

const WELCOME = 1, LOCKED = 2, BY_PHONE = {
	CALLS: ['Calls', 'The phone\'s own app: dials and shows who called. KiraOS opens it from this menu and gives it the colours of the look.'],
	CONTACTS: ['Contacts', 'The phone\'s own app: names and numbers on the phone and the SIM card.'],
	MESSAGES: ['Messages', 'The phone\'s own app for texts. A sign for new ones shows on our start screen and on the back screen.'],
	CAMERA: ['Camera', 'The phone\'s own camera. Its photos open in our Photos app, where Enhance makes them cleaner.'],
	GALLERY: ['Gallery', 'The phone\'s own viewer.\n\n*Try Photos: that one is ours, with Enhance.'],
	VIDEO: ['Video', 'The phone\'s own player for films on the card.'],
	MUSIC: ['Music', 'The phone\'s own player. Ours adds: folders of songs, the last song after a restart, a volume bar in the look, and the side button for pause and next song while the phone is closed.'],
	RADIO: ['Radio', 'The phone\'s own FM radio, with headphones as its aerial.'],
	CLOCK: ['Clock', 'The phone\'s own alarms. They ring in the middle of our apps too.'],
	FILES: ['Files', 'The phone\'s own list of files.\n\nMP3 files that are chosen there now play in Music. Before, the phone could not open them.'],
	RECORDER: ['Recorder', 'The phone\'s own sound recorder. It also opens when the side button is held.'],
	QRCODE: ['QR code', 'The phone\'s own reader.'],
	PHONESET: ['Phone settings', 'The phone\'s own settings: alarms, sounds, SIM, Bluetooth.'],
	BROWSER: ['Old browser', 'The phone\'s own one, for the internet of 2005. It never went online here. Our Browser does.'],
	EMAIL: ['Email', 'The phone\'s own app. Our Gmail app took its place.'],
	STORE: ['Store', 'The phone\'s own page. The shop behind it is gone.'],
}, NET = {
	WEB: ['Browser', 'Real websites on this phone.\n\nA program on the PC, or a script on the iPhone, opens the page and sends the picture over Bluetooth. The phone sends back keys and an arrow.'],
	GOOGLE: ['Google', 'Our Browser, opened with a search.'],
	WHATSAPP: ['WhatsApp', 'WhatsApp Web over Bluetooth: chats, voice messages, and calls that take turns.\n\nThe chip can\'t play and record at once, so * switches who speaks.'],
	YOUTUBE: ['YouTube', 'Video over Bluetooth, sideways on the whole screen.\n\nOur own picture code sends only the parts that change. The sound comes along.'],
	GMAIL: ['Gmail', 'Mail through our Browser over Bluetooth.'],
	INSTAGRM: ['Instagram', 'Photos and messages through our Browser over Bluetooth.'],
	IPHONE: ['iPhone', 'Browsing without a PC. The phone joins the iPhone\'s Bluetooth hotspot with a small TCP/IP of our own, and a script on the iPhone opens the pages.'],
};
let mode = 'start', app = null, sys = null, recent = null, sound = 4, volumeEnds = 0, shut = false, holds = WELCOME, usedAt = Date.now(), generation = 0;

/* One thing at a time may use the machine that draws the start screen */
let busy = Promise.resolve();
const alone = f => (busy = busy.then(f, f).catch(e => console.error(e.stack || e)));
async function sysWith() {
	sys ||= await Machine.make();
	sys.deaf = true;
	sys.u8().set(new Uint8Array(state.buffer), sys.x.home_state());
	sys.x.set_battery(battery.bars, 4);
	return sys;
}
const drawHome = () => alone(async () => {
	const m = await sysWith();
	if (await m.call('home', holds) && !app) paint(m);        /* 0 = nothing has changed */
});
const drawBack = () => alone(async () => {
	const m = await sysWith();
	if (await m.call('back')) showBack(m, m.x.back_picture());
});

function goHome() {
	generation++;
	if (app) app.dead = true;
	app = null;
	mode = 'home';
	queue = [];
	held = 0;
	keepChoices();
	drawHome();
	drawBack();
}
/* What was chosen in Settings. On the phone HOME.APP keeps it, the next time the menu opens. */
function keepChoices() {
	if (!state[H.STARTED]) return;
	const old = kept('save HOME'), k = old ? bytes(old) : new Uint8Array(8);
	k.set([2, state[H.LOOK], k[2], state[H.MODE], state[H.BACK], state[H.LEFT], 1, state[H.MENU]]);
	if (text(k) !== old) store.set('save HOME', text(k));
}

/* Starts app number n of the module. name is whose record on the card it uses. */
async function run(n, name) {
	const now = ++generation;
	if (app) app.dead = true;
	queue = [];
	const m = await Machine.make();
	if (now !== generation) return new Promise(() => {});
	app = m;
	mode = 'app';
	m.isHome = n === 0;
	m.onpause = () => { if (app === m && !m.leaving) paint(m); };
	const at = m.x.running(), best = 'best ' + name;
	name.padEnd(8).split('').forEach((c, i) => m.view().setUint8(at + i, c.charCodeAt(0)));
	m.view().setUint16(m.x.best(), +kept(best) || 0, true);
	const ok = await m.call('run', n);
	if (app !== m) return new Promise(() => {});
	m.finish();
	const v = m.view().getUint16(m.x.best(), true);
	if (v) store.set(best, v);
	m.dead = true;
	return ok;
}

const numberOf = name => KIRA_APPS.indexOf(name);
async function start(name) {                            /* an app of ours, by the name of its file */
	if (numberOf(name) > 0) return run(numberOf(name), name);
	about = NET[name] || BY_PHONE[name] || [name, 'This one only runs on the phone.'];
	return run(numberOf('ABOUT'), 'ABOUT');
}

async function menu() {
	for (;;) {
		state[H.OPEN] = state[H.PHONE] = 0;
		await run(0, 'HOME');
		if (state[H.OPEN]) {
			const f = files.filter(f => f.folder === 'APPS' && f.ext === 'APP')[state[H.OPEN] - 1];
			await start(f.name.trimEnd());
		} else if (state[H.PHONE]) {
			await alone(async () => {
				const m = await sysWith();
				let at = 0;
				at = await m.call('phone_app', state[H.PHONE]);
				recent = at ? m.string(at, 8).trimEnd() : '';
			});
			await start(recent);
		} else {
			return goHome();
		}
	}
}

async function direct(name) {
	await start(name);
	if (state[H.RECENT]) return menu();
	goHome();
}

async function unlock() {
	if (state[H.PIN]) {
		state[H.UNLOCK] = 2;
		await run(numberOf('PIN'), 'PIN');
		const right = state[H.UNLOCK] === 1;
		state[H.UNLOCK] = 0;
		if (right) holds = 0;
		return goHome();
	}
	holds = 0;
	drawHome();
}

function key(k) {
	usedAt = Date.now();
	if (shut) return;
	if (mode === 'app') {
		if (k === KEYS.END) {
			if (!app.leaving) leaveApp();
			return;
		}
		if (k === KEYS.SIDE && !app.isHome) return void sideKey();
		return press(k);
	}
	if (mode !== 'home') return;
	if (holds) return void unlock();
	if (k === KEYS.VOLUP || k === KEYS.VOLDOWN) return volume(k === KEYS.VOLUP ? 1 : -1);
	if (k === KEYS.OK || k === KEYS.MENU || k === KEYS.UP) return void menu();
	if (k === KEYS.SIDE) { state[H.RECENT] = 1; return void menu(); }
	if (k === KEYS.RSOFT) return void direct('CAMERA');
	if (k === KEYS.CALL) return void direct('CALLS');
	if (k === KEYS.DOWN) return void direct('PHONESET');
	if (k === KEYS.LSOFT || k === KEYS.LEFT) alone(async () => {
		const m = await sysWith(), name = m.string(m.x.left(), 8).trimEnd();
		if (name !== 'NOTICES') direct(name);
	});
}

/* Ends the app, then shows the start screen, whatever the app had open below */
async function leaveApp() {
	const m = app;
	if (m.isHome) return goHome();
	m.leaving = true;
	queue = [KEYS.END];
	held = 0;
	if (wake) wake();
	const end = Date.now() + 1500;
	/* its own code may still save; what comes after it is not the menu but the start screen */
	while (!m.dead && Date.now() < end) {
		if (!queue.length) press(KEYS.END);
		await sleep(15);
	}
	goHome();
}
async function sideKey() {                              /* the apps used last, from inside an app */
	const m = app;
	m.leaving = true;
	queue = [KEYS.END];
	if (wake) wake();
	const end = Date.now() + 1500;
	while (!m.dead && Date.now() < end) await sleep(10);
	generation++;
	if (app) app.dead = true;
	state[H.RECENT] = 2;
	menu();
}

async function volume(step) {
	sound = Math.max(0, Math.min(7, sound + step));
	await alone(async () => {
		const m = await sysWith();
		if (await m.call('home', 0) && await m.call('volume', sound) && mode === 'home') paint(m);
	});
	clearTimeout(volumeEnds);
	volumeEnds = setTimeout(() => { if (mode === 'home') drawHome(); }, 1500);
}

function cover(to) {
	shut = to;
	$('phone').classList.toggle('shut', shut);
	$('cover').textContent = shut ? 'Open the phone' : 'Close the phone';
	if (!shut) return;
	if (state[H.PIN] && Date.now() - usedAt >= state[H.PIN] * 60000) holds = LOCKED;
	if (holds !== LOCKED) holds = WELCOME;
	if (app) leaveApp(); else goHome();
}

/* ---- Buttons and keyboard ---- */

const SIGNS = ['1', '2 abc', '3 def', '4 ghi', '5 jkl', '6 mno', '7 pqrs', '8 tuv', '9 wxyz', '*', '0', '#'];
for (const s of SIGNS) {
	const [d, t = ''] = s.split(' '), b = document.createElement('button');
	b.dataset.key = d === '*' ? 'STAR' : d === '#' ? 'HASH' : d;
	b.innerHTML = d + (t ? '<small>' + t + '</small>' : '');
	$('numbers').append(b);
}
for (const b of document.querySelectorAll('[data-key]')) {
	const k = KEYS[b.dataset.key];
	b.tabIndex = -1;
	b.addEventListener('pointerdown', e => { e.preventDefault(); if (b.setPointerCapture) b.setPointerCapture(e.pointerId); key(k); });
	for (const t of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(t, () => release(k));
	b.addEventListener('contextmenu', e => e.preventDefault());
}
const BOARD = { ArrowUp: 'UP', ArrowDown: 'DOWN', ArrowLeft: 'LEFT', ArrowRight: 'RIGHT', Enter: 'OK', Backspace: 'BACK', Escape: 'END',
	q: 'LSOFT', w: 'RSOFT', m: 'MENU', c: 'CALL', s: 'SIDE', '+': 'VOLUP', '=': 'VOLUP', '-': 'VOLDOWN', '*': 'STAR', '#': 'HASH' };
const named = e => /^\d$/.test(e.key) ? e.key : BOARD[e.key.length === 1 ? e.key.toLowerCase() : e.key];
addEventListener('keydown', e => {
	const n = named(e);
	if (n === undefined || e.ctrlKey || e.metaKey || e.altKey) return;
	if (e.key === 'Enter' && document.activeElement && document.activeElement.matches('button, a')) return;
	e.preventDefault();
	if (!e.repeat) key(KEYS[n]);
});
addEventListener('keyup', e => { const n = named(e); if (n !== undefined) release(KEYS[n]); });
addEventListener('blur', () => { held = 0; });
$('cover').onclick = () => cover(!shut);
$('outside').onclick = () => cover(false);
$('lock').onclick = () => { holds = LOCKED; if (shut) cover(false); if (app) leaveApp(); else goHome(); };
$('restart').onclick = () => { holds = state[H.PIN] ? LOCKED : WELCOME; if (shut) cover(false); goHome(); };
for (const b of document.querySelectorAll('[data-open]')) b.onclick = async () => {
	b.blur();
	if (shut) cover(false);
	if (state[H.PIN] && holds === LOCKED) return;
	holds = 0;
	if (app) { app.dead = true; generation++; }
	direct(b.dataset.open);
};
setInterval(() => { if (mode === 'home' && !shut && !holds) drawHome(); if (shut) drawBack(); }, 5000);

/* ---- On ---- */

(async () => {
	try {
		Machine.module = await WebAssembly.compile(await unpack(KIRA_WASM));
		for (const f of KIRA_CARD) addFile(f.path, f.size, f.data && await unpack(f.data), f.js);
		addFile('APPS/GAMEBOY/SAVES.GBS', SAVES, gameSaves());
	} catch (e) {
		say('This browser is too old for the simulation: ' + e.message);
		return;
	}
	/* what was chosen in Settings and in PIN, as first_look() in system.c reads it */
	const home = kept('save HOME'), pin = kept('save PIN');
	const k = home ? bytes(home) : [2, 1, 0, 0, 0, 0, 1, 1];
	state[H.LOOK] = k[1];
	state[H.MODE] = k[6] ? k[3] : 0;
	state[H.BACK] = k[4];
	state[H.LEFT] = k[5];
	state[H.MENU] = k[7];
	const p = pin ? bytes(pin) : [];
	if (p.length === 4) state[H.PIN] = Math.min(30, p[2] | p[3] << 8) || 30;
	if (state[H.PIN]) holds = LOCKED;
	state[H.STARTED] = 1;
	goHome();
	window.kira = { key: n => key(KEYS[n]), release: n => release(KEYS[n]), get mode() { return mode; }, start: direct, files };     /* for tests */
})();
})();
