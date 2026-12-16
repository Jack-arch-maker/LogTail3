#!/usr/bin/env python3
"""Demo helper: writes a fast-growing fake log so LogTail's features can be shown live.

Usage:
    python3 tools/demo_log_generator.py DIR [--rotate SECONDS] [--rate LINES_PER_SEC]

Writes DIR/app-<n>.log. With --rotate, a new file is started every SECONDS seconds,
which demonstrates Auto-Load switching to the newest file.
"""
import argparse, os, random, time, datetime

LEVELS = ["INFO"] * 6 + ["DEBUG"] * 3 + ["WARN"] * 2 + ["ERROR"]
MSGS = ["processed request id={i} latency={ms}ms", "cache miss key=user:{i}",
        "connected to db pool size=8", "retrying upstream call attempt={a}",
        "NullPointerException in OrderService.handle()", "user {i} logged in"]

def main():
    p = argparse.ArgumentParser()
    p.add_argument("dir")
    p.add_argument("--rotate", type=float, default=0)
    p.add_argument("--rate", type=float, default=10)
    a = p.parse_args()
    os.makedirs(a.dir, exist_ok=True)
    n, i, started = 1, 0, time.time()
    path = os.path.join(a.dir, f"app-{n}.log")
    print("writing", path)
    while True:
        if a.rotate and time.time() - started > a.rotate:
            n, started = n + 1, time.time()
            path = os.path.join(a.dir, f"app-{n}.log")
            print("rotated ->", path)
        i += 1
        lvl = random.choice(LEVELS)
        msg = random.choice(MSGS).format(i=i, ms=random.randint(1, 900), a=random.randint(1, 5))
        ts = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]
        with open(path, "a", encoding="utf-8") as f:    # open/close each line, like many loggers
            f.write(f"{ts} {lvl:5} [worker-{i % 4}] {msg}\n")
        time.sleep(1.0 / a.rate)

if __name__ == "__main__":
    main()
