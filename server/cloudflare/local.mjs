// The relay on this PC, over TLS like the real one, for the emulator: node local.mjs KEY.pem CERT.pem [code]
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { createServer } from 'node:https';
import { Relay } from './relay.js';

const [key, cert, code] = process.argv.slice(2);
const relay = new Relay({ code });
let frames = 0, bytes = 0;
const server = createServer({ key: readFileSync(key), cert: readFileSync(cert) }, (q, r) => r.end('Sandtris online play is running.\n'));
server.on('upgrade', (q, s, head) => {
	const hash = createHash('sha1').update(q.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
	s.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${hash}\r\n\r\n`);
	const frame = (op, d) => Buffer.concat([Buffer.from(d.length < 126 ? [0x80 | op, d.length] : [0x80 | op, 126, d.length >> 8, d.length & 255]), d]);
	const me = relay.join({ send: (d) => s.write(frame(2, d)), close: () => s.end(frame(8, Buffer.alloc(0))) }, q.socket.remoteAddress);
	console.log('connected', q.url, relay.players.size);
	let b = head;
	const read = () => {
		for (;;) {
			if (b.length < 6) return;
			const op = b[0] & 15, short = b[1] & 127, h = short === 126 ? 4 : 2, n = short === 126 ? b.readUInt16BE(2) : short;
			if (!(b[1] & 128) || short === 127) { console.log('BAD FRAME'); return s.destroy(); }
			if (b.length < h + 4 + n) return;
			const d = Buffer.from(b.subarray(h + 4, h + 4 + n));
			for (let k = 0; k < n; k++) d[k] ^= b[h + (k & 3)];
			b = b.subarray(h + 4 + n);
			frames++; bytes += n;
			if (op === 8) return relay.leave(me);
			if (op === 2) relay.receive(me, d);
			else if (op !== 10) console.log('frame of kind', op);
		}
	};
	s.on('data', (d) => { b = Buffer.concat([b, d]); read(); });
	s.on('error', () => { });
	s.on('close', () => { relay.leave(me); console.log('left', relay.players.size, 'frames', frames, 'bytes', bytes); });
	setTimeout(() => s.writable && s.write(frame(9, Buffer.from('hi'))), 3000);      // a ping, which has to be answered
	read();
});
setInterval(() => relay.sweep(), 5000);
server.on('tlsClientError', (e) => console.log('TLS:', e.code, e.message));
server.listen(29471, '127.0.0.1', () => console.log('listening'));
