"""Capture Launcher performance logs and compare runs on the same device."""

import argparse
import os
from pathlib import Path
import re
import select
import time
from collections import defaultdict


PHASES = ("idle", "status-in", "status-out", "carousel")
TIMINGS = ("record_us", "compose_us", "backend_us", "flush_us", "total_us", "interval_us")
BACKEND_STAGES = ("begin_us", "wait_surface_us", "present_us", "flush_us")


def capture(port, output, timeout):
    deadline = time.monotonic() + timeout
    data = bytearray()
    with output.open("wb") as log:
        while time.monotonic() < deadline:
            try:
                fd = os.open(port, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
            except OSError:
                time.sleep(0.05)
                continue
            try:
                while time.monotonic() < deadline:
                    ready, _, _ = select.select([fd], [], [], 0.25)
                    if not ready:
                        continue
                    chunk = os.read(fd, 65536)
                    if not chunk:
                        break
                    log.write(chunk)
                    log.flush()
                    data.extend(chunk)
                    if b"launcher_perf end" in data:
                        return
            except OSError:
                pass
            finally:
                os.close(fd)
    raise ValueError(f"timed out before Launcher profile ended. Partial log saved to {output}")


def read_run(path):
    reports, frames = {}, defaultdict(list)
    data = path.read_text(errors="replace")
    end = data.rfind("launcher_perf end")
    start = data.rfind("launcher_perf begin", 0, end)
    if end < 0 or start < 0:
        raise ValueError(f"{path} has no complete Launcher profile")
    lines = data[start:end].splitlines()
    phases = (*PHASES, "drag") if "drag=1" in lines[0].split() else PHASES
    for line in lines[1:]:
        match = re.search(r"launcher_perf (frame|phase) (.*)", line)
        if not match:
            continue
        fields = dict(part.split("=", 1) for part in match[2].split() if "=" in part)
        key = (fields.pop("phase"), int(fields.pop("round")))
        values = {name: int(value) for name, value in fields.items()}
        if match[1] == "frame":
            frames[key].append(values)
        else:
            reports[key] = values
    for phase in phases:
        for round_number in range(4):
            key = (phase, round_number)
            report = reports.get(key)
            if not report or report["presented"] != len(frames[key]) or report["errors"] or report["overflow"]:
                raise ValueError(f"{path} has an incomplete or failed phase {phase}, round {round_number}")
    return reports, frames


def percentile(values, percent):
    ordered = sorted(values)
    if not ordered:
        return None
    return ordered[(len(ordered) * percent + 99) // 100 - 1]


def summarize(path):
    reports, frames = read_run(path)
    print(path)
    print("phase        frames  idle  interval ms p50/p95   record   compose   backend   flush    total"
          "   frame >16.7ms  interval >16.7ms")
    phases = (*PHASES, "drag") if ("drag", 0) in reports else PHASES
    stage_rows = []
    for phase in phases:
        measured = [frame for (name, _), rows in frames.items() if name == phase for frame in rows]
        idle = sum(report["idle"] for (name, _), report in reports.items() if name == phase)
        interval = [frame["interval_us"] for frame in measured if frame["interval_us"]]
        if not measured:
            print(f"{phase:11} {0:7} {idle:5}")
            continue
        medians = [percentile([frame[key] for frame in measured], 50) / 1000 for key in TIMINGS[:-1]]
        cadence = [percentile(interval, p) for p in (50, 95)]
        cadence_text = "/".join(f"{value/1000:5.2f}" if value is not None else "  n/a" for value in cadence)
        slow_frames = sum(frame["total_us"] > 16667 for frame in measured)
        slow_intervals = sum(value > 16667 for value in interval)
        print(f"{phase:11} {len(measured):7} {idle:5} {cadence_text:>19}"
              + "".join(f" {value:8.2f}" for value in medians)
              + f" {slow_frames:10}/{len(measured):<4} {slow_intervals:13}/{len(interval)}")
        if all(all(key in frame for key in BACKEND_STAGES) for frame in measured):
            stages = [percentile([frame[key] for frame in measured], 50) / 1000 for key in BACKEND_STAGES]
            presents = percentile([frame["presents"] for frame in measured], 50)
            byte_count = percentile([frame["bytes"] for frame in measured], 50)
            stage_rows.append(f"{phase:11}" + "".join(f" {value:8.2f}" for value in stages)
                              + f" {presents:9} {byte_count:10}")
    if stage_rows:
        print("backend p50      begin    ready  present    flush   presents      bytes")
        print("\n".join(stage_rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    reader = commands.add_parser("capture")
    reader.add_argument("--port", required=True)
    reader.add_argument("--timeout", type=float, default=60)
    reader.add_argument("output", type=Path)
    compare = commands.add_parser("compare")
    compare.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    try:
        if args.command == "capture":
            capture(args.port, args.output, args.timeout)
            summarize(args.output)
        else:
            for log in args.logs:
                summarize(log)
    except (KeyError, OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
