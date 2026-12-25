"""A slow line between a co-op client and its server, for the installed probes.

Set JA2_COOP_TEST_LINK and every client a probe starts goes through a relay on
this computer, for example:

    JA2_COOP_TEST_LINK="delay=40 jitter=15 kbit=8000"          a good VPN
    JA2_COOP_TEST_LINK="delay=150 jitter=60 kbit=2000 stall=20:3"   a bad one

delay   milliseconds each way (a round trip takes twice as long)
jitter  up to this many milliseconds more, different for every piece
kbit    kilobits per second each way; 0 or absent means no limit
stall   every so many seconds nothing arrives for so many seconds, as when a
        wireless network drops packets

The order of the bytes never changes, as with TCP. What the relay holds is
bounded, so a sender that is too fast notices it. As long as the server does
not listen, the relay refuses callers as the server's computer would.
"""
import atexit
from collections import deque
import os
import random
import socket
import subprocess
import threading
import time

VARIABLE = "JA2_COOP_TEST_LINK"
CHUNK = 16 * 1024
HELD = 256 * 1024


def parse_link(text):
    """The settings in the variable's text; None when there is no slow line."""
    if not text or not text.strip():
        return None
    link = {"delay": 0.0, "jitter": 0.0, "kbit": 0.0, "stall": (0.0, 0.0)}
    for word in text.split():
        name, separator, value = word.partition("=")
        if not separator or name not in link:
            raise ValueError(f"{VARIABLE}: what is {word!r}?")
        if name == "stall":
            every, colon, length = value.partition(":")
            link[name] = (float(every), float(length)) if colon else (0.0, 0.0)
            if not colon or link[name][0] <= link[name][1] or link[name][1] <= 0:
                raise ValueError(f"{VARIABLE}: stall is <every>:<length> in seconds")
        else:
            link[name] = float(value)
            if link[name] < 0:
                raise ValueError(f"{VARIABLE}: {name} is negative")
    return link


class Schedule:
    """When each piece arrives at the other end."""

    def __init__(self, link, start, chance=random.random):
        self.delay, self.jitter = link["delay"] / 1000, link["jitter"] / 1000
        self.rate = link["kbit"] * 1000 / 8
        self.every, self.length = link["stall"]
        self.start, self.chance = start, chance
        self.sent, self.arrived = start, start

    def arrival(self, now, size):
        # The line sends one piece after the other, and none overtakes another.
        self.sent = max(self.sent, now) + (size / self.rate if self.rate else 0)
        due = max(self.sent + self.delay + self.jitter * self.chance(), self.arrived)
        if self.every:
            into = (due - self.start) % self.every
            if into > self.every - self.length:
                due += self.every - into
        self.arrived = due
        return due


def listens(port):
    """Whether somebody listens on the port, without calling them."""
    return subprocess.run(["lsof", "-nP", f"-iTCP:{port}", "-sTCP:LISTEN", "-t"], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=False).stdout.strip() != b""


class Direction:
    """Carries one direction of one connection until either end closes."""

    def __init__(self, source, target, schedule, count, over=lambda: None):
        self.source, self.target, self.schedule, self.count, self.over = source, target, schedule, count, over
        self.pieces, self.held, self.ended, self.dead = deque(), 0, False, False
        self.changed = threading.Condition()

    def start(self):
        threading.Thread(target=self.read, daemon=True).start()
        threading.Thread(target=self.write, daemon=True).start()

    def read(self):
        while True:
            with self.changed:
                self.changed.wait_for(lambda: self.held < HELD or self.ended)
                if self.ended:
                    return
            try:
                data = self.source.recv(CHUNK)
            except OSError:
                data = b""
            if self.dead:
                return
            now = time.monotonic()
            with self.changed:
                self.pieces.append((self.schedule.arrival(now, len(data)), data))
                self.held += len(data)
                self.changed.notify_all()
            if not data:
                return
            self.count(now, len(data))

    def write(self):
        while True:
            with self.changed:
                self.changed.wait_for(lambda: self.pieces)
                due, data = self.pieces[0]
            time.sleep(max(0.0, due - time.monotonic()))
            if self.dead:
                return
            try:
                if data:
                    self.target.sendall(data)
                else:
                    self.target.shutdown(socket.SHUT_WR)
            except OSError:
                data = b""
            with self.changed:
                self.pieces.popleft()
                self.held -= len(data)
                self.ended = self.ended or not data
                self.changed.notify_all()
            if not data:
                # A closed end closes the other one too: the game never uses half a connection.
                for end in (self.source, self.target):
                    try:
                        end.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
                self.over()
                return


class SlowLink:
    def __init__(self, server_port, link):
        self.server_port, self.link = server_port, link
        self.connections, self.bytes, self.seconds = 0, {"to server": 0, "to client": 0}, {}
        self.lock = threading.Lock()
        self.directions = []
        # The relay keeps this port number but holds the port only while the server listens: a port that
        # is held without listening swallows callers on a Mac instead of refusing them.
        with socket.create_server(("127.0.0.1", 0)) as unused:
            self.port = unused.getsockname()[1]
        self.listener = None
        threading.Thread(target=self.serve, daemon=True).start()

    def counter(self, way):
        def count(now, size):
            with self.lock:
                self.bytes[way] += size
                key = (way, int(now))
                self.seconds[key] = self.seconds.get(key, 0) + size
        return count

    def serve(self):
        while True:
            while not listens(self.server_port):
                time.sleep(0.5)
            self.listener = socket.create_server(("127.0.0.1", self.port))
            while True:
                try:
                    client, _ = self.listener.accept()
                except OSError:
                    break
                threading.Thread(target=self.connect, args=(client,), daemon=True).start()

    def check_server(self):
        """A connection ended: refuse callers again when the server is gone."""
        if not listens(self.server_port):
            try:
                self.listener.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self.listener.close()

    def connect(self, client):
        time.sleep(2 * self.link["delay"] / 1000)
        try:
            server = socket.create_connection(("127.0.0.1", self.server_port), 5)
        except OSError:
            client.close()
            return
        server.settimeout(None)
        with self.lock:
            self.connections += 1
        now = time.monotonic()
        for end in (client, server):
            end.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        ways = [Direction(client, server, Schedule(self.link, now), self.counter("to server")),
                Direction(server, client, Schedule(self.link, now), self.counter("to client"), self.check_server)]
        with self.lock:
            self.directions += ways
        for way in ways:
            way.start()

    def die(self):
        """The connections there are fall silent for good, and neither end is told, as when a computer
        changes networks. New connections work."""
        with self.lock:
            for way in self.directions:
                way.dead = True

    def summary(self):
        with self.lock:
            busiest = max((size for (way, _), size in self.seconds.items() if way == "to client"), default=0)
            return (f"slow line to port {self.server_port}: {self.connections} connection(s), "
                    f"{self.bytes['to client'] // 1024} KB to the client (at most {busiest // 1024} KB in a second), "
                    f"{self.bytes['to server'] // 1024} KB to the server")


relays = []         # one for each client the probe started, in that order


def through_slow_link(server_port):
    """The port a client should use: the server's own, or that of a new relay to it."""
    link = parse_link(os.environ.get(VARIABLE))
    if link is None:
        return server_port
    relay = SlowLink(server_port, link)
    relays.append(relay)
    atexit.register(lambda: print(relay.summary(), flush=True))
    return relay.port
