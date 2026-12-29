#!/usr/bin/env python3
"""Measures running CopyCan apps: file size, memory, idle CPU, and how soon a copy is saved.

    python3 bench/app.py Blood=./copycan [Swift=./CopyCanSwift ...]

With several apps, the rounds take turns, so that all of them see the same machine. The numbers
are medians over the rounds. It takes over the clipboard while it runs. On Linux, run it under
xvfb-run or on a desktop you are not using.
"""
import os
import platform
import statistics
import subprocess
import sys
import tempfile
import time

ROUNDS, SETTLE, IDLE, COPIES = 3, 3.0, 8.0, 10
SYSTEM = platform.system()


def usage(pid):
    """Memory in MB and CPU seconds used so far."""
    if SYSTEM == "Linux":
        with open(f"/proc/{pid}/stat") as f:
            fields = f.read().rsplit(")", 1)[1].split()
        ticks = int(fields[11]) + int(fields[12])
        rss = int(fields[21]) * os.sysconf("SC_PAGE_SIZE")
        return rss / 1e6, ticks / os.sysconf("SC_CLK_TCK")
    if SYSTEM == "Darwin":
        rss, cpu = subprocess.check_output(["ps", "-o", "rss=,time=", "-p", str(pid)], text=True).split()
        seconds = 0.0
        for part in cpu.split(":"):
            seconds = seconds * 60 + float(part)
        return int(rss) * 1024 / 1e6, seconds
    out = subprocess.check_output(
        ["powershell", "-NoProfile", "-Command",
         f"$p = Get-Process -Id {pid}; [string]$p.WorkingSet64 + ' ' + [long]$p.TotalProcessorTime.TotalMilliseconds"],
        text=True).split()
    return int(out[0]) / 1e6, int(out[1]) / 1000


def copy(text):
    cmd = {"Linux": ["xclip", "-selection", "clipboard"], "Darwin": ["pbcopy"], "Windows": ["clip"]}[SYSTEM]
    subprocess.run(cmd, input=text.encode(), check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def one_round(binary):
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as home:
        path = os.path.join(home, ".clipboard_history.txt")
        with open(path, "wb") as f:  # a full history of 1 KB texts
            for i in range(50):
                text = f"entry {i} ".ljust(1000, "x").encode()
                f.write(b"%d\n%d\n%s\n" % (1700000000 - i, len(text), text))
        env = dict(os.environ, HOME=home, USERPROFILE=home)
        app = subprocess.Popen([binary], env=env, stderr=subprocess.DEVNULL)
        try:
            time.sleep(SETTLE)
            memory, before = usage(app.pid)
            started = time.monotonic()
            time.sleep(IDLE)
            _, after = usage(app.pid)
            cpu = 100 * (after - before) / (time.monotonic() - started)
            waits = []
            for i in range(COPIES):
                text = f"benchmark copy {i}"
                copy(text)
                done = time.monotonic()
                while True:
                    try:
                        with open(path, "rb") as f:
                            if text.encode() in f.read(200):
                                break
                    except OSError:
                        pass  # being replaced
                    if time.monotonic() - done > 5:
                        sys.exit(f"{binary} did not save a copy within 5 seconds")
                    time.sleep(0.001)
                waits.append(1000 * (time.monotonic() - done))
                time.sleep(0.13)  # not a divisor of the 500 ms at which macOS apps look
            if app.poll() is not None:
                sys.exit(f"{binary} stopped with {app.returncode}")
            return memory, cpu, statistics.median(waits)
        finally:
            app.kill()
            app.wait()


def main():
    apps = [arg.split("=", 1) for arg in sys.argv[1:]]
    if not apps or any(len(a) != 2 for a in apps):
        sys.exit(__doc__)
    results = {name: [] for name, _ in apps}
    for _ in range(ROUNDS):
        for name, binary in apps:
            results[name].append(one_round(os.path.abspath(binary)))
    print(f"{SYSTEM} {platform.release()} on {platform.machine()}, median of {ROUNDS} rounds\n")
    print("| App | File size | Memory | Idle CPU | Copy to saved |")
    print("|---|---|---|---|---|")
    for name, binary in apps:
        memory, cpu, wait = (statistics.median(column) for column in zip(*results[name]))
        print(f"| {name} | {os.path.getsize(binary) / 1000:.0f} KB | {memory:.1f} MB | {cpu:.2f}% | {wait:.0f} ms |")


main()
