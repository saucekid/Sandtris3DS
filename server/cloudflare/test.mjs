import assert from 'node:assert/strict';
import test from 'node:test';
import { Relay, SILENCE, WAITING } from './relay.js';

const enc = new TextEncoder();
const pack = (kind, data = '') => { const d = typeof data === 'string' ? enc.encode(data) : data; return new Uint8Array([(d.length + 1) >> 8, (d.length + 1) & 255, kind.charCodeAt(0), ...d]); };
function setup(options) {
	const clock = { t: 0 }, relay = new Relay({ now: () => clock.t, ...options });
	const client = (hello, address = 'x') => {
		const c = { got: [], closed: false };
		c.me = relay.join({ send: (m) => { assert.equal(m.length, (m[0] << 8 | m[1]) + 2); c.got.push(String.fromCharCode(...m.subarray(2))); }, close: () => { c.closed = true; } }, address);
		c.send = (kind, data) => relay.receive(c.me, pack(kind, data));
		c.take = () => c.got.splice(0);
		if (hello) c.send('H', hello);
		return c;
	};
	return { clock, relay, client };
}
const empty = (r) => assert.deepEqual([r.players.size, r.rooms.size, r.addresses.size, r.anybody], [0, 0, 0, null]);

test('anybody', () => {
	const { relay, client } = setup();
	const a = client('SNDT1 ANY'); assert.deepEqual(a.take(), ['W']);
	const b = client('SNDT1 ANY'); assert.deepEqual([a.take(), b.take()], [['P0'], ['P1']]);
	const c = client('SNDT1 ANY'); assert.deepEqual(c.take(), ['W']);
	a.send('D', 'hello'); assert.deepEqual([a.take(), b.take(), c.take()], [[], ['Dhello'], []]);
	relay.leave(b.me); assert.deepEqual([a.take(), a.closed, b.closed], [['L'], true, true]);
	relay.leave(c.me); empty(relay);
});
test('rooms', () => {
	const { relay, client } = setup();
	const a = client('SNDT1 MAKE'), [w] = a.take(); assert.match(w, /^W[A-Z3-9]{4}$/);
	const no = client('SNDT1 JOIN 0000'); assert.deepEqual([no.take(), no.closed], [['EC'], true]);
	const b = client('SNDT1 JOIN ' + w.slice(1).toLowerCase()); assert.deepEqual([a.take(), b.take()], [['P0'], ['P1']]);
	const late = client('SNDT1 JOIN ' + w.slice(1)); assert.deepEqual(late.take(), ['EC']);
	relay.leave(a.me); assert.deepEqual(b.take(), ['L']); empty(relay);
});
test('messages in pieces and several at once', () => {
	const { relay, client } = setup();
	const a = client('SNDT1 ANY'), b = client('SNDT1 ANY'); a.take(); b.take();
	const all = new Uint8Array([...pack('D', 'one'), ...pack('K'), ...pack('D', new Uint8Array(1200).fill(65))]);
	for (let k = 0; k < all.length; k += 50) relay.receive(a.me, all.subarray(k, k + 50));
	assert.deepEqual(b.take(), ['Done', 'D' + 'A'.repeat(1200)]); assert.deepEqual(a.take(), ['K']);
	relay.receive(b.me, all); assert.equal(a.take().length, 2);
});
test('refused', () => {
	const { relay, client } = setup({ perAddress: 2 });
	for (const h of ['SNDT2 ANY', 'SNDT1', 'SNDT1 WHAT', 'x']) { const c = client(h); assert.deepEqual([c.take(), c.closed], [['EV'], true]); }
	const quiet = client(); quiet.send('D', 'x'); assert.ok(quiet.closed);
	for (const bad of [[0, 0, 65], [5, 0, 65]]) { const c = client(); relay.receive(c.me, new Uint8Array(bad)); assert.ok(c.closed); }
	client('SNDT1 MAKE'); client('SNDT1 MAKE'); assert.deepEqual(client('SNDT1 MAKE').take(), ['EF']);
	assert.equal(client('SNDT1 MAKE', 'y').take()[0][0], 'W');
	const m = setup({ most: 1 }); m.client('SNDT1 MAKE'); assert.deepEqual(m.client('SNDT1 MAKE', 'z').take(), ['EF']);
});
test('too much, too quiet, too long', () => {
	const { clock, relay, client } = setup();
	const loud = client('SNDT1 MAKE'); for (let k = 0; k < 200; k++) relay.receive(loud.me, new Uint8Array(0)); assert.ok(loud.closed);
	const big = client('SNDT1 MAKE'); for (let k = 0; k < 90 && !big.closed; k++) relay.receive(big.me, new Uint8Array([...pack('D', new Uint8Array(1200)), ...pack('D', new Uint8Array(1200))])); assert.ok(big.closed);
	const a = client('SNDT1 MAKE'), b = client('SNDT1 ANY');
	clock.t += SILENCE / 2; a.send('K'); clock.t += SILENCE / 2 + 1; relay.sweep(); assert.deepEqual([a.closed, b.closed], [false, true]);
	while (clock.t < WAITING + 1000) { clock.t += 4000; a.send('K'); relay.sweep(); }
	assert.ok(a.closed); empty(relay);
});
test('a socket that is already gone', () => {
	const { relay, client } = setup();
	const a = client('SNDT1 ANY'), b = client('SNDT1 ANY');
	b.me.socket.send = () => { throw new Error('gone'); };
	a.send('D', 'x'); assert.ok(a.closed); assert.equal(a.got.at(-1), 'L'); empty(relay);
});
