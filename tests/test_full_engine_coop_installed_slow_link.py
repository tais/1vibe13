import os
import socket
import threading
import time
import unittest
from unittest import mock

import full_engine_coop_installed_slow_link as slow


class SlowLinkTests(unittest.TestCase):
    def test_settings(self):
        self.assertIsNone(slow.parse_link(None))
        self.assertIsNone(slow.parse_link(" "))
        self.assertEqual(slow.parse_link("delay=40 jitter=15 kbit=8000 stall=20:3"),
                         {"delay": 40, "jitter": 15, "kbit": 8000, "stall": (20, 3)})
        for wrong in ("delay", "speed=3", "delay=-1", "stall=3", "stall=3:3", "stall=3:0"):
            with self.assertRaises(ValueError):
                slow.parse_link(wrong)

    def test_schedule(self):
        # 100 ms each way and 8 kilobits (1000 bytes) a second.
        line = slow.Schedule(slow.parse_link("delay=100 kbit=8"), 0)
        self.assertAlmostEqual(line.arrival(0, 500), 0.6)
        self.assertAlmostEqual(line.arrival(0, 500), 1.1)     # waits for the piece before it
        self.assertAlmostEqual(line.arrival(5, 1000), 6.1)    # the line had been free
        # Jitter never lets a piece overtake another.
        chances = iter((1.0, 0.0))
        line = slow.Schedule(slow.parse_link("delay=10 jitter=100"), 0, lambda: next(chances))
        first, second = line.arrival(1, 1), line.arrival(1.01, 1)
        self.assertAlmostEqual(first, 1.11)
        self.assertEqual(second, first)
        # Nothing arrives in the last three of every twenty seconds.
        line = slow.Schedule(slow.parse_link("stall=20:3"), 0)
        self.assertAlmostEqual(line.arrival(16.9, 1), 16.9)
        self.assertAlmostEqual(line.arrival(17.5, 1), 20)
        self.assertAlmostEqual(line.arrival(21, 1), 21)

    def test_without_the_variable_nothing_changes(self):
        with mock.patch.dict(os.environ):
            os.environ.pop(slow.VARIABLE, None)
            self.assertEqual(slow.through_slow_link(60005), 60005)

    def reach(self, port):
        until = time.monotonic() + 10
        while True:
            try:
                return socket.create_connection(("127.0.0.1", port), 5)
            except ConnectionRefusedError:
                self.assertLess(time.monotonic(), until)
                time.sleep(0.05)

    def test_relay(self):
        with socket.socket() as unused:
            unused.bind(("127.0.0.1", 0))
            port = unused.getsockname()[1]
            relay = slow.SlowLink(port, slow.parse_link("delay=50"))
            with self.assertRaises(ConnectionRefusedError):    # the server does not listen yet
                socket.create_connection(("127.0.0.1", relay.port), 5)
        with socket.create_server(("127.0.0.1", port)) as listener:
            client = self.reach(relay.port)
            begun = time.monotonic()
            server, _ = listener.accept()
            for end in (client, server):
                end.settimeout(10)
            client.sendall(b"question")
            self.assertEqual(server.recv(100), b"question")
            sent = os.urandom(700_000)                        # more than the relay holds
            threading.Thread(target=server.sendall, args=(sent,), daemon=True).start()
            received = b""
            while len(received) < len(sent):
                received += client.recv(65536)
            self.assertEqual(received, sent)
            self.assertGreater(time.monotonic() - begun, 0.2)  # connect, there and back
            listener.close()
            server.close()
            self.assertEqual(client.recv(1), b"")
            client.close()
            self.assertIn("1 connection(s), 683 KB to the client", relay.summary())
        until = time.monotonic() + 10
        while True:                                            # and it is gone again
            try:
                socket.create_connection(("127.0.0.1", relay.port), 5).close()
            except ConnectionRefusedError:
                break
            self.assertLess(time.monotonic(), until)
            time.sleep(0.05)
        with socket.create_server(("127.0.0.1", port)):        # until the server is back
            self.reach(relay.port).close()

    def test_dead_line(self):
        with socket.create_server(("127.0.0.1", 0)) as listener:
            relay = slow.SlowLink(listener.getsockname()[1], slow.parse_link("delay=1"))
            old = self.reach(relay.port)
            server, _ = listener.accept()
            server.settimeout(0.5)
            old.sendall(b"one")
            self.assertEqual(server.recv(10), b"one")
            relay.die()
            old.sendall(b"two")
            with self.assertRaises(socket.timeout):            # nothing arrives any more
                server.recv(10)
            old.close()
            with self.assertRaises(socket.timeout):            # and nobody hears that it ended
                server.recv(10)
            new = self.reach(relay.port)
            again, _ = listener.accept()
            again.settimeout(10)
            new.sendall(b"three")
            self.assertEqual(again.recv(10), b"three")
            for end in (new, again, server):
                end.close()


if __name__ == "__main__":
    unittest.main()
