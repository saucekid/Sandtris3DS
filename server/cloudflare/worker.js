// Runs the relay on Cloudflare. One object holds everybody: it wakes when somebody connects and is gone when nobody is left.
import { DurableObject } from 'cloudflare:workers';
import { Relay } from './relay.js';

export class SandtrisRelay extends DurableObject {
	relay = new Relay();
	timer = null;
	fetch(request) {
		const [theirs, ours] = Object.values(new WebSocketPair());
		ours.accept();
		ours.binaryType = 'arraybuffer';
		const me = this.relay.join(ours, request.headers.get('CF-Connecting-IP') ?? '?');
		ours.addEventListener('message', (e) => typeof e.data === 'string' ? this.relay.leave(me) : this.relay.receive(me, new Uint8Array(e.data)));
		for (const end of ['close', 'error']) ours.addEventListener(end, () => this.relay.leave(me));
		this.timer ??= setInterval(() => {
			this.relay.sweep();
			if (!this.relay.players.size) { clearInterval(this.timer); this.timer = null; }
		}, 5000);
		return new Response(null, { status: 101, webSocket: theirs });
	}
}

export default {
	fetch(request, env) {
		if (new URL(request.url).pathname !== '/play') return new Response('Sandtris online play is running.\n');
		if (request.headers.get('Upgrade')?.toLowerCase() !== 'websocket') return new Response('Expected a WebSocket.\n', { status: 426 });
		return env.RELAY.get(env.RELAY.idFromName('everybody')).fetch(request);
	},
};
