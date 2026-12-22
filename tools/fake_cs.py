# /// script
# requires-python = ">=3.11"
# dependencies = []
# ///
"""A fake DCC-EX command station for testing the fast clock.

It speaks only the clock commands, with the same rules as CommandStation-EX:
  <JC>         reply <jC mmmm> to the sender (time only, no rate)
  <JC mm rr>   if the minute changed: store it and broadcast <jC mm rr>;
               if the minute did not change: do nothing
Other frames are logged and ignored.

With --tick RATE it acts like JMRI driving the clock: every 60/RATE real
seconds it sets the next minute at that rate and broadcasts it. With
--stop-after SECONDS the ticking stops but clients stay connected, like a
JMRI pause.

Usage: uv run tools/fake_cs.py [--port 2560] [--start 06:00] [--tick 4] [--stop-after 30]
"""

import argparse
import asyncio
import re
from datetime import datetime


class ClockState:
    def __init__(self, minutes: int, rate: int):
        self.minutes = minutes
        self.rate = rate

    def handle(self, frame: str) -> tuple[str | None, str | None]:
        """Returns (reply to the sender, broadcast to all clients)."""
        parts = frame.split()
        if not parts or parts[0] != "JC":
            return None, None
        if len(parts) == 1:
            return f"<jC {self.minutes}>", None
        if len(parts) == 3 and all(re.fullmatch(r"-?\d+", p) for p in parts[1:]):
            minutes, rate = int(parts[1]), int(parts[2])
            if minutes == self.minutes:
                return None, None
            self.minutes, self.rate = minutes, rate
            return None, f"<jC {minutes} {rate}>"
        return None, None


def log(msg: str) -> None:
    print(f"{datetime.now():%H:%M:%S.%f}"[:-3], msg, flush=True)


class Server:
    def __init__(self, state: ClockState):
        self.state = state
        self.clients: set[asyncio.StreamWriter] = set()

    def broadcast(self, text: str) -> None:
        log(f"broadcast {text}")
        for w in list(self.clients):
            w.write(text.encode() + b"\n")

    async def client(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        peer = writer.get_extra_info("peername")
        log(f"connected {peer}")
        self.clients.add(writer)
        buf = ""
        try:
            while data := await reader.read(256):
                buf += data.decode(errors="replace")
                while "<" in buf and ">" in buf[buf.index("<"):]:
                    start = buf.index("<")
                    end = buf.index(">", start)
                    frame, buf = buf[start + 1 : end].strip(), buf[end + 1 :]
                    log(f"from {peer[0]}: <{frame}>")
                    reply, bcast = self.state.handle(frame)
                    if reply:
                        log(f"reply {reply}")
                        writer.write(reply.encode() + b"\n")
                    if bcast:
                        self.broadcast(bcast)
        except ConnectionError:
            pass
        finally:
            self.clients.discard(writer)
            log(f"disconnected {peer}")

    async def tick(self, rate: int, stop_after: float | None) -> None:
        loop = asyncio.get_running_loop()
        end = loop.time() + stop_after if stop_after else None
        while True:
            await asyncio.sleep(60 / rate)
            if end and loop.time() > end:
                log("ticking stopped (clients stay connected)")
                return
            _, bcast = self.state.handle(f"JC {(self.state.minutes + 1) % 1440} {rate}")
            if bcast:
                self.broadcast(bcast)


async def main() -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port", type=int, default=2560)
    p.add_argument("--start", default="06:00", help="starting fast time, HH:MM")
    p.add_argument("--tick", type=int, metavar="RATE", help="drive the clock like JMRI at this rate")
    p.add_argument("--stop-after", type=float, metavar="SECONDS", help="stop ticking after this long")
    args = p.parse_args()

    h, m = (int(x) for x in args.start.split(":"))
    server = Server(ClockState(h * 60 + m, 0))
    srv = await asyncio.start_server(server.client, "0.0.0.0", args.port)
    log(f"fake command station on port {args.port}, time {args.start}")
    if args.tick:
        asyncio.create_task(server.tick(args.tick, args.stop_after))
    async with srv:
        await srv.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
