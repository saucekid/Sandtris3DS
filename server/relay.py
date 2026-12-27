#!/usr/bin/env python3
"""The Sandtris relay: brings two consoles together and passes their messages on. Python 3.11 or newer, nothing else.

    python relay.py                      listens on every address, port 29470

It never looks inside a match. Each side runs its own board and checks the other's (docs/multiplayer.md), so there
is nothing here to cheat with, nothing is stored, and no name or Mii is ever written to the log.

A message is two bytes of length (big end first), then one letter and what goes with it:
    from a console   H "SNDT1 ANY" | "SNDT1 MAKE" | "SNDT1 JOIN ABCD"     first of all, once
                     D bytes    for the other player          K    still here
    to a console     W code     waiting (no code: for anybody)    P 0|1    paired; 0 is the host
                     E C|V|F    no such code | wrong version | full     L    the other one left
                     D bytes    from the other player         K    still here
"""
import argparse
import asyncio
import logging
import secrets
import signal
import time

VERSION = 'SNDT1'
LETTERS = 'ACDEFGHJKLMNPQRTUVWXY34679'          # none that look or sound like another
MOST = 1201                                     # letter and payload
HELLO, SILENCE, WAITING = 10, 20, 15 * 60       # seconds
RATE, BURST = 64 * 1024, 128 * 1024             # bytes a second from one console; a match needs about 1 K
log = logging.getLogger('relay')


class Player:
    def __init__(self, reader, writer):
        self.reader, self.writer = reader, writer
        self.peer = None
        self.code = None
        self.allow, self.at = BURST, time.monotonic()

    def send(self, kind, data=b''):
        w = self.writer
        if w.is_closing():
            return
        if w.transport.get_write_buffer_size() > 256 * 1024:        # it stopped reading
            w.close()
            return
        w.write((len(data) + 1).to_bytes(2, 'big') + kind + data)

    async def read(self, wait):
        async with asyncio.timeout(wait):
            n = int.from_bytes(await self.reader.readexactly(2), 'big')
            if not 1 <= n <= MOST:
                raise ValueError('length')
            m = await self.reader.readexactly(n)
        now = time.monotonic()
        self.allow = min(BURST, self.allow + (now - self.at) * RATE) - n - 2
        self.at = now
        if self.allow < 0:
            raise ValueError('too fast')
        return m[:1], m[1:]


class Relay:
    def __init__(self, most=500, per_address=8, code=None):
        self.most, self.per_address, self.fixed = most, per_address, code
        self.rooms, self.anybody, self.count, self.addresses = {}, None, 0, {}
        self.matches = 0

    def new_code(self):
        if self.fixed and self.fixed not in self.rooms:
            return self.fixed
        while True:
            c = ''.join(secrets.choice(LETTERS) for _ in range(4))
            if c not in self.rooms:
                return c

    def pair(self, host, guest):
        host.peer, guest.peer = guest, host
        self.rooms.pop(host.code, None)
        if self.anybody is host:
            self.anybody = None
        host.send(b'P', b'0')
        guest.send(b'P', b'1')
        self.matches += 1
        log.info('match %d started, %d connected', self.matches, self.count)

    def greet(self, me, data):
        """What the first message asks for. False: refused, and told why."""
        words = data.decode('ascii', 'replace').split()
        if len(words) < 2 or words[0] != VERSION:
            me.send(b'E', b'V')
            return False
        if words[1] == 'ANY':
            other = self.anybody
            if other and not other.writer.is_closing():
                self.pair(other, me)
            else:
                self.anybody = me
                me.send(b'W')
        elif words[1] == 'MAKE':
            me.code = self.new_code()
            self.rooms[me.code] = me
            me.send(b'W', me.code.encode())
        elif words[1] == 'JOIN' and len(words) > 2:
            other = self.rooms.get(words[2].upper()[:8])
            if not other or other.writer.is_closing():
                me.send(b'E', b'C')
                return False
            self.pair(other, me)
        else:
            me.send(b'E', b'V')
            return False
        return True

    async def serve(self, reader, writer):
        me = Player(reader, writer)
        where = (writer.get_extra_info('peername') or ('?',))[0]
        self.count += 1
        self.addresses[where] = self.addresses.get(where, 0) + 1
        try:
            kind, data = await me.read(HELLO)
            if kind != b'H':
                return
            if self.count > self.most or self.addresses[where] > self.per_address:
                me.send(b'E', b'F')
                return
            if not self.greet(me, data):
                return
            began = time.monotonic()
            while True:
                kind, data = await me.read(SILENCE)
                if kind == b'D' and me.peer:
                    me.peer.send(b'D', data)
                    if me.peer.writer.is_closing():
                        return
                elif kind == b'K':
                    me.send(b'K')
                    if not me.peer and time.monotonic() - began > WAITING:
                        return
                elif kind != b'D':
                    return
        except (asyncio.IncompleteReadError, TimeoutError, ValueError, OSError):
            pass
        finally:
            self.count -= 1
            self.addresses[where] -= 1
            if not self.addresses[where]:
                del self.addresses[where]
            if self.rooms.get(me.code) is me:
                del self.rooms[me.code]
            if self.anybody is me:
                self.anybody = None
            if me.peer:
                other, me.peer.peer, me.peer = me.peer, None, None
                other.send(b'L')
                other.writer.close()
            try:
                await asyncio.wait_for(writer.drain(), 2)               # let a goodbye out before closing
            except (OSError, TimeoutError):
                pass
            writer.close()


async def main():
    p = argparse.ArgumentParser(description='Sandtris online relay')
    p.add_argument('--host', default=None, help='address to listen on (default: all)')
    p.add_argument('--port', type=int, default=29470)
    p.add_argument('--most', type=int, default=500, help='connections at once')
    p.add_argument('--per-address', type=int, default=8, help='connections from one address')
    p.add_argument('--code', help='for tests: the first room gets this code')
    a = p.parse_args()
    logging.basicConfig(level=logging.INFO, format='%(asctime)s %(message)s')
    relay = Relay(a.most, a.per_address, a.code)
    server = await asyncio.start_server(relay.serve, a.host, a.port, limit=8192)
    log.info('listening on port %d', a.port)
    try:
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, server.close)
    except NotImplementedError:                                          # Windows
        pass
    async with server:
        try:
            await server.serve_forever()
        except asyncio.CancelledError:
            pass


if __name__ == '__main__':
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
