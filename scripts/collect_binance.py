#!/usr/bin/env python3
"""Reconstruct a Binance Spot BTCUSDT top-5 book from REST snapshot + diff-depth events.

Uses the documented U/u update-id synchronization procedure. Writes a row only
when a diff event has been applied to a synchronized local book. Reconnects and
re-snapshots after a sequence gap. Public market data only.
"""
import argparse, asyncio, csv, json, time, urllib.request
from pathlib import Path
import websockets

REST = "https://api.binance.com/api/v3/depth?symbol={symbol}&limit=1000"
WS = "wss://stream.binance.com:9443/ws/{symbol}@depth@100ms"
FIELDS = ["timestamp_ns", "update_id"] + [f"{side}_{i}_{field}" for side in ("bid", "ask") for i in range(1, 6) for field in ("px", "qty")]

def get_snapshot(symbol):
    req = urllib.request.Request(REST.format(symbol=symbol.upper()), headers={"User-Agent": "lob-research/1.0"})
    with urllib.request.urlopen(req, timeout=10) as response:
        return json.loads(response.read())

def apply_side(book, updates, reverse):
    for price, qty in updates:
        p, q = float(price), float(qty)
        if q == 0.0:
            book.pop(p, None)
        else:
            book[p] = q
    # Keep memory bounded while preserving enough levels for top-5 output.
    if len(book) > 1500:
        keys = sorted(book, reverse=reverse)[1000:]
        for key in keys:
            book.pop(key, None)

def row_for(ts, update_id, bids, asks):
    bp = sorted(bids.items(), reverse=True)[:5]
    ap = sorted(asks.items())[:5]
    if len(bp) < 5 or len(ap) < 5 or bp[0][0] >= ap[0][0]:
        return None
    row = [ts, update_id]
    for levels in (bp, ap):
        for price, qty in levels:
            row.extend([price, qty])
    return row

async def run(symbol, duration, output):
    output.parent.mkdir(parents=True, exist_ok=True)
    deadline = time.monotonic() + duration
    count = 0
    with output.open("w", newline="") as f:
        writer = csv.writer(f); writer.writerow(FIELDS)
        while time.monotonic() < deadline:
            bids, asks, last_id = {}, {}, 0
            try:
                async with websockets.connect(WS.format(symbol=symbol.lower()), ping_interval=20,
                                              ping_timeout=20, max_size=2**20) as ws:
                    # Buffer stream events before taking REST snapshot to avoid a race.
                    buffered = []
                    snapshot_task = asyncio.create_task(asyncio.to_thread(get_snapshot, symbol))
                    while not snapshot_task.done():
                        try:
                            buffered.append(json.loads(await asyncio.wait_for(ws.recv(), timeout=2)))
                        except asyncio.TimeoutError:
                            pass
                    snap = await snapshot_task
                    last_id = int(snap["lastUpdateId"])
                    bids = {float(p): float(q) for p, q in snap["bids"]}
                    asks = {float(p): float(q) for p, q in snap["asks"]}
                    events = iter(buffered)
                    synchronized = False
                    async def process(event):
                        nonlocal last_id, synchronized, count
                        first, final = int(event["U"]), int(event["u"])
                        if final <= last_id:
                            return
                        if not synchronized:
                            if not (first <= last_id + 1 <= final):
                                return
                            synchronized = True
                        elif first != last_id + 1:
                            raise RuntimeError(f"depth sequence gap: expected {last_id+1}, got U={first}, u={final}")
                        apply_side(bids, event.get("b", []), True)
                        apply_side(asks, event.get("a", []), False)
                        last_id = final
                        row = row_for(time.time_ns(), last_id, bids, asks)
                        if row:
                            writer.writerow(row); count += 1
                            if count % 500 == 0: f.flush()
                    for event in events:
                        await process(event)
                    while time.monotonic() < deadline:
                        event = json.loads(await asyncio.wait_for(ws.recv(), timeout=10))
                        await process(event)
            except asyncio.CancelledError:
                raise
            except Exception as exc:
                print(f"collector reconnect/resync: {exc}", flush=True)
                await asyncio.sleep(1)
    print(f"saved {count} synchronized snapshots to {output}")

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--symbol", default="BTCUSDT")
    p.add_argument("--duration", type=int, default=3600)
    p.add_argument("--out", default="data/raw/btcusdt_l2.csv")
    a = p.parse_args()
    asyncio.run(run(a.symbol, a.duration, Path(a.out)))
if __name__ == "__main__": main()
