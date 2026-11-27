#!/usr/bin/env python3
"""Run LR6 message-intensity experiments and write reproducible CSV data."""
import argparse
import csv
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "data"
RAW = DATA / "raw"
RESULTS = DATA / "results.csv"

FIELDS = [
    "experiment", "case", "student_id", "seed", "rate_hz", "run",
    "duration_ms", "bucket_ms", "total", "timer", "x11", "peak_bucket",
    "actual_timer_hz", "message_rate_hz", "dispatch_avg_ms",
    "dispatch_max_ms", "jitter_avg_ms", "jitter_max_ms", "render_avg_ms",
    "render_max_ms", "overflow",
    "audit", "check", "exit_code", "json", "buckets", "log",
]


def parse_summary(output):
    for line in output.splitlines():
        if not line.startswith("SUMMARY "):
            continue
        result = {}
        for part in line.split()[1:]:
            if "=" in part:
                key, value = part.split("=", 1)
                result[key] = value
        return result
    raise RuntimeError("SUMMARY line not found")


def safe_name(text):
    return re.sub(r"[^A-Za-z0-9_.-]+", "_", text)


def save_text(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def run_case(binary, rate, run, duration_ms, bucket_ms, warmup_ms):
    name = f"rate{rate}_run{run}"
    json_path = RAW / f"{name}.json"
    buckets_path = RAW / f"{name}-buckets.csv"
    log_path = RAW / f"{name}.log"
    command = [
        str(binary), "--auto", "--quiet",
        "--rate", str(rate),
        "--duration-ms", str(duration_ms),
        "--bucket-ms", str(bucket_ms),
        "--warmup-ms", str(warmup_ms),
        "--json", str(json_path),
        "--buckets", str(buckets_path),
        "--log", str(log_path),
    ]
    result = subprocess.run(command, text=True, capture_output=True,
                            timeout=duration_ms / 1000.0 + 30.0,
                            check=False)
    save_text(RAW / f"{name}.stdout", result.stdout)
    save_text(RAW / f"{name}.stderr", result.stderr)
    if result.returncode != 0:
        raise RuntimeError(
            f"{name} failed with exit code {result.returncode}\n"
            + result.stderr)
    summary = parse_summary(result.stdout)
    document = json.loads(json_path.read_text(encoding="utf-8"))
    if document["aggregation_check"] != "OK" or summary["check"] != "OK":
        raise RuntimeError(f"{name} aggregation check failed")
    if int(summary["audit"]) != int(summary["total"]):
        raise RuntimeError(f"{name} hook audit mismatch")
    duration = float(summary["duration_ms"])
    row = {
        "experiment": "timer_rate",
        "case": f"rate={rate}",
        "student_id": document["student_id"],
        "seed": document["seed"],
        "rate_hz": rate,
        "run": run,
        "duration_ms": f"{duration:.3f}",
        "bucket_ms": document["bucket_ms"],
        "total": summary["total"],
        "timer": summary["timer"],
        "x11": summary["x11"],
        "peak_bucket": summary["peak_bucket"],
        "actual_timer_hz": summary["actual_timer_hz"],
        "message_rate_hz": f"{int(summary['total']) / (duration / 1000.0):.3f}",
        "dispatch_avg_ms": summary["dispatch_avg_ms"],
        "dispatch_max_ms": summary["dispatch_max_ms"],
        "jitter_avg_ms": summary["jitter_avg_ms"],
        "jitter_max_ms": summary["jitter_max_ms"],
        "render_avg_ms": summary["render_avg_ms"],
        "render_max_ms": summary["render_max_ms"],
        "overflow": summary["overflow"],
        "audit": summary["audit"],
        "check": summary["check"],
        "exit_code": result.returncode,
        "json": str(json_path.relative_to(ROOT)),
        "buckets": str(buckets_path.relative_to(ROOT)),
        "log": str(log_path.relative_to(ROOT)),
    }
    return row


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--rates", default="10,50,100")
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--duration-ms", type=int, default=5000)
    parser.add_argument("--bucket-ms", type=int, default=100)
    parser.add_argument("--warmup-ms", type=int, default=1000)
    parser.add_argument("--binary", type=Path, default=ROOT / "build" / "lr6")
    args = parser.parse_args()

    if not os.environ.get("DISPLAY"):
        print("DISPLAY is not set", file=sys.stderr)
        return 2
    if not args.binary.exists():
        print(f"binary not found: {args.binary}", file=sys.stderr)
        return 2
    rates = [int(value) for value in args.rates.split(",") if value]

    RAW.mkdir(parents=True, exist_ok=True)
    rows = []
    for rate in rates:
        for run in range(1, args.repeats + 1):
            print(f"rate={rate} Hz run={run}", flush=True)
            rows.append(run_case(args.binary, rate, run, args.duration_ms,
                                 args.bucket_ms, args.warmup_ms))
    with RESULTS.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)
    print(f"wrote {RESULTS.relative_to(ROOT)} ({len(rows)} runs)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
