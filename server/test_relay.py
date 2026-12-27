"""python -m unittest test_relay    (from this folder)"""
import asyncio
import unittest

import relay


class Client:
    @classmethod
    async def open(cls, port, hello=None):
        c = cls()
        c.r, c.w = await asyncio.open_connection('127.0.0.1', port)
        if hello:
            c.send(b'H', hello)
        return c

    def send(self, kind, data=b''):
        self.w.write((len(data) + 1).to_bytes(2, 'big') + kind + data)

    async def get(self):
        async with asyncio.timeout(3):
            n = int.from_bytes(await self.r.readexactly(2), 'big')
            m = await self.r.readexactly(n)
        return m[:1], m[1:]

    async def ended(self):
        async with asyncio.timeout(3):
            return await self.r.read() == b''


class Tests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.relay = relay.Relay(per_address=6)
        self.server = await asyncio.start_server(self.relay.serve, '127.0.0.1', 0)
        self.port = self.server.sockets[0].getsockname()[1]
        self.open = []

    async def asyncTearDown(self):
        for c in self.open:
            c.w.close()
        self.server.close()
        await asyncio.sleep(.05)
        self.assertEqual((self.relay.count, self.relay.addresses, self.relay.rooms, self.relay.anybody), (0, {}, {}, None))

    async def client(self, hello=None):
        c = await Client.open(self.port, hello)
        self.open.append(c)
        return c

    async def test_anybody(self):
        a = await self.client(b'SNDT1 ANY')
        self.assertEqual(await a.get(), (b'W', b''))
        b = await self.client(b'SNDT1 ANY')
        self.assertEqual((await a.get(), await b.get()), ((b'P', b'0'), (b'P', b'1')))
        c = await self.client(b'SNDT1 ANY')
        self.assertEqual(await c.get(), (b'W', b''))                      # a third one waits for a fourth

    async def test_code_and_messages(self):
        a = await self.client(b'SNDT1 MAKE')
        k, code = await a.get()
        self.assertEqual((k, len(code)), (b'W', 4))
        self.assertTrue(set(code.decode()) <= set(relay.LETTERS))
        b = await self.client(b'SNDT1 JOIN ' + code.lower())
        self.assertEqual((await a.get(), await b.get()), ((b'P', b'0'), (b'P', b'1')))
        for i in range(200):
            a.send(b'D', bytes([i]) * (1 + i * 6))
            b.send(b'D', bytes([255 - i]) * 9)
        for i in range(200):
            self.assertEqual(await b.get(), (b'D', bytes([i]) * (1 + i * 6)))
            self.assertEqual(await a.get(), (b'D', bytes([255 - i]) * 9))
        c = await self.client(b'SNDT1 JOIN ' + code)                      # a code works once
        self.assertEqual(await c.get(), (b'E', b'C'))
        a.w.close()
        self.assertEqual(await b.get(), (b'L', b''))
        self.assertTrue(await b.ended())

    async def test_refusals(self):
        for hello, answer in ((b'SNDT9 ANY', b'V'), (b'SNDT1 JOIN QQQQ', b'C'), (b'SNDT1', b'V'), (b'\xff\xfe', b'V')):
            c = await self.client(hello)
            self.assertEqual(await c.get(), (b'E', answer))
            self.assertTrue(await c.ended())

    async def test_too_many(self):
        for _ in range(6):
            await self.client(b'SNDT1 MAKE')
        await asyncio.sleep(.05)
        c = await self.client(b'SNDT1 MAKE')
        self.assertEqual(await c.get(), (b'E', b'F'))

    async def test_rubbish(self):
        for raw in (b'\0\0', b'\xff\xffabc', b'GET / HTTP/1.1\r\n\r\n', b'\0\1Q'):
            c = await self.client()
            c.w.write(raw)
            self.assertTrue(await c.ended())

    async def test_flood(self):
        a = await self.client(b'SNDT1 MAKE')
        await a.get()
        for _ in range(400):
            a.send(b'D', b'x' * 1200)
        with self.assertRaises((asyncio.IncompleteReadError, ConnectionError, OSError)):
            await a.get()

    async def test_silence(self):
        was, relay.SILENCE = relay.SILENCE, .2
        try:
            a = await self.client(b'SNDT1 ANY')
            await a.get()
            self.assertTrue(await a.ended())
        finally:
            relay.SILENCE = was

    async def test_keepalive(self):
        a = await self.client(b'SNDT1 ANY')
        await a.get()
        a.send(b'K')
        self.assertEqual(await a.get(), (b'K', b''))


if __name__ == '__main__':
    unittest.main()
