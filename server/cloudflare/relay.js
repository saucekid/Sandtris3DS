// The same relay as ../relay.py, for places that speak WebSocket. The messages are described there; here a binary frame
// carries any number of them, or a part of one. Nothing is stored and nothing about a player is logged.
const VERSION = 'SNDT1';
const LETTERS = 'ACDEFGHJKLMNPQRTUVWXY34679';       // none that look or sound like another
const MOST = 1201;                                  // letter and payload
export const HELLO = 10e3, SILENCE = 20e3, WAITING = 15 * 60e3;
const RATE = 64 * 1024, BURST = 128 * 1024;         // bytes a second from one console
const FRAMES = 25, MANY = 100;                      // frames a second; the game sends about 8

export class Relay {
	constructor({ most = 300, perAddress = 8, code = '', now = Date.now } = {}) {
		Object.assign(this, { most, perAddress, fixed: code, now });
		this.players = new Set(); this.rooms = new Map(); this.addresses = new Map(); this.anybody = null;
	}
	// socket: send(Uint8Array) and close()
	join(socket, address) {
		const t = this.now();
		const me = { socket, address, peer: null, code: null, greeted: false, began: t, heard: t, at: t, allow: BURST, frames: MANY, rest: new Uint8Array(0) };
		this.players.add(me);
		this.addresses.set(address, (this.addresses.get(address) ?? 0) + 1);
		return me;
	}
	send(to, kind, data = new Uint8Array(0)) {
		const m = new Uint8Array(3 + data.length), n = data.length + 1;
		m[0] = n >> 8; m[1] = n; m[2] = kind.charCodeAt(0); m.set(data, 3);
		try { to.socket.send(m); } catch { this.leave(to); }
	}
	say(to, kind, text) { this.send(to, kind, new TextEncoder().encode(text)); }
	leave(me) {
		if (!this.players.delete(me)) return;
		const n = this.addresses.get(me.address) - 1;
		if (n) this.addresses.set(me.address, n); else this.addresses.delete(me.address);
		if (this.rooms.get(me.code) === me) this.rooms.delete(me.code);
		if (this.anybody === me) this.anybody = null;
		const other = me.peer;
		me.peer = null;
		if (other) { other.peer = null; this.send(other, 'L'); this.leave(other); }
		try { me.socket.close(); } catch { }
	}
	receive(me, bytes) {
		if (!this.players.has(me)) return;
		const t = this.now(), s = (t - me.at) / 1000;
		me.at = me.heard = t;
		me.allow = Math.min(BURST, me.allow + s * RATE) - bytes.length;
		me.frames = Math.min(MANY, me.frames + s * FRAMES) - 1;
		if (me.allow < 0 || me.frames < 0) return this.leave(me);
		const all = new Uint8Array(me.rest.length + bytes.length);
		all.set(me.rest); all.set(bytes, me.rest.length);
		let at = 0;
		while (all.length - at >= 2) {
			const n = all[at] << 8 | all[at + 1];
			if (n < 1 || n > MOST) return this.leave(me);
			if (all.length - at < n + 2) break;
			this.message(me, String.fromCharCode(all[at + 2]), all.subarray(at + 3, at + 2 + n));
			if (!this.players.has(me)) return;
			at += n + 2;
		}
		me.rest = all.slice(at);
	}
	message(me, kind, data) {
		if (!me.greeted) {
			me.greeted = true;
			if (kind !== 'H') return this.leave(me);
			if (this.players.size > this.most || this.addresses.get(me.address) > this.perAddress) return this.refuse(me, 'F');
			return this.greet(me, new TextDecoder().decode(data).split(/\s+/));
		}
		if (kind === 'D') { if (me.peer) this.send(me.peer, 'D', data); }
		else if (kind === 'K') this.send(me, 'K');
		else this.leave(me);
	}
	refuse(me, why) { this.say(me, 'E', why); this.leave(me); }
	greet(me, [version, want, code = '']) {
		if (version !== VERSION) return this.refuse(me, 'V');
		if (want === 'ANY') {
			if (this.anybody) return this.pair(this.anybody, me);
			this.anybody = me;
			this.send(me, 'W');
		} else if (want === 'MAKE') {
			me.code = this.newCode();
			this.rooms.set(me.code, me);
			this.say(me, 'W', me.code);
		} else if (want === 'JOIN') {
			const other = this.rooms.get(code.toUpperCase());
			if (!other) return this.refuse(me, 'C');
			this.pair(other, me);
		} else this.refuse(me, 'V');
	}
	newCode() {
		if (this.fixed && !this.rooms.has(this.fixed)) return this.fixed;
		for (;;) {
			const c = Array.from(crypto.getRandomValues(new Uint32Array(4)), (r) => LETTERS[r % LETTERS.length]).join('');
			if (!this.rooms.has(c)) return c;
		}
	}
	pair(host, guest) {
		host.peer = guest; guest.peer = host;
		if (this.rooms.get(host.code) === host) this.rooms.delete(host.code);
		if (this.anybody === host) this.anybody = null;
		this.say(host, 'P', '0'); this.say(guest, 'P', '1');
	}
	// now and then: those who have gone quiet, never said anything, or wait for nobody
	sweep() {
		const t = this.now();
		for (const p of [...this.players]) if (t - p.heard > (p.greeted ? SILENCE : HELLO) || (!p.peer && t - p.began > WAITING)) this.leave(p);
	}
}
