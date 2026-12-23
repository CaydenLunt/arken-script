"""Build and run the standalone Arken frontend benchmarks."""
import argparse
import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import sys
import tempfile

from fixtures import generate, SIZES, WORKLOADS

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
FRONT = ROOT / "compiler/frontend"
STAGES = ("lexer", "parser", "resolver", "frontend")
SCHEMA = 1


def build(folder):
    cc = os.environ.get("CC", "cl" if os.name == "nt" else "cc")
    compiler = shutil.which(cc)
    if not compiler:
        raise RuntimeError(f"compiler {cc} unavailable (use a developer shell on Windows)")
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    flags = (["/nologo", "/O2", "/DNDEBUG", "/std:c11", "/W4", "/WX",
              "/D_CRT_SECURE_NO_WARNINGS"] if msvc else
             ["-std=c11", "-O2", "-DNDEBUG", "-Wall", "-Wextra", "-Werror", "-pedantic"])
    env = os.environ.copy()
    for key in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(key, None)
    version = subprocess.run([compiler] + ([] if msvc else ["--version"]),
                             capture_output=True, env=env, errors="replace")
    common = [HERE/"harness.c", HERE/"replay.c", FRONT/"lexer/lexer.c", FRONT/"parser/parser.c"]
    binaries = []
    for probe in (False, True):
        binary = folder / ("probe" if probe else "measure")
        if os.name == "nt":
            binary = binary.with_suffix(".exe")
        sources = common + ([HERE/"memory.c"] if probe else [FRONT/"ast/ast.c", FRONT/"resolver.c"])
        extra = (["/DPROBE"] if msvc else ["-DPROBE"]) if probe else []
        out = ["/Fe:" + str(binary)] if msvc else ["-o", str(binary)]
        subprocess.run([compiler, *flags, *extra, *map(str, sources), *out],
                       cwd=folder, env=env, check=True, stdout=sys.stderr)
        binaries.append(binary)
    return binaries, {"compiler": compiler, "flags": flags,
                      "version": (version.stderr+version.stdout if msvc else
                                  version.stdout+version.stderr).strip().splitlines()[0],
                      "binary_sha256": hashlib.sha256(binaries[0].read_bytes()).hexdigest()}


def environment():
    cpu = platform.processor()
    if sys.platform.startswith("linux") and Path("/proc/cpuinfo").exists():
        cpu = next((line.split(":", 1)[1].strip() for line in
                    Path("/proc/cpuinfo").read_text().splitlines() if line.startswith("model name")), cpu)

    def git(*args):
        if shutil.which("git"):
            proc = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, errors="replace")
            if proc.returncode == 0:
                return proc.stdout.strip()
        return None

    status = git("status", "--porcelain")
    return {"os": platform.platform(), "machine": platform.machine(), "cpu": cpu,
            "logical_cpus": os.cpu_count(), "python": platform.python_version(),
            "clock": "QueryPerformanceCounter" if os.name == "nt" else "CLOCK_MONOTONIC",
            "commit": git("rev-parse", "HEAD"), "dirty": None if status is None else bool(status),
            "utc": datetime.datetime.now(datetime.timezone.utc).isoformat()}


def summarize(samples, n, size):
    if not samples or any(not math.isfinite(t) or t <= 0 for t in samples):
        raise ValueError("invalid elapsed time or insufficient clock resolution")
    median = statistics.median(samples)
    return {"elapsed_ns": samples, "median_ns": median, "min_ns": min(samples),
            "max_ns": max(samples), "stdev_ns": statistics.stdev(samples) if len(samples)>1 else None,
            "declarations_s": n*1e9/median, "bytes_s": size*1e9/median}


def validate(data, fixture, n, stage, reps):
    resolves = stage in ("frontend", "resolver")
    expected = {"tokens": fixture.tokens, "nodes": fixture.nodes if stage != "lexer" else 0,
                "declarations": n if stage != "lexer" else 0,
                "references": fixture.references if resolves else 0,
                "cross_file": fixture.cross_file if resolves else 0}
    for key, value in expected.items():
        if data[key] != value:
            raise ValueError(f"{stage} {key}: got {data[key]}, expected {value}")
    if len(data["ticks"]) != reps or data["frequency"] <= 0:
        raise ValueError("invalid sample count or frequency")
    return expected


def measure(binaries, paths, stage, fixture, n, warmups, reps):
    def invoke(binary):
        run = subprocess.run([str(binary), stage, str(warmups), str(reps), *map(str, paths)],
                             check=True, capture_output=True, text=True)
        return json.loads(run.stdout)

    data = invoke(binaries[0])
    counts = validate(data, fixture, n, stage, reps)
    probe = invoke(binaries[1])
    validate(probe, fixture, n, stage, 0)
    size = sum(map(len, fixture.sources))
    samples = [t*1e9/data["frequency"] for t in data["ticks"]]
    return {**summarize(samples, n, size), "bytes": size, "counts": counts,
            "frequency": data["frequency"], "peak_bytes": probe["peak_bytes"],
            "allocation_calls": probe["allocation_calls"]}


def read_baseline(path):
    if not path:
        return {}
    report = json.loads(path.read_text(encoding="utf-8"))
    if report["schema"] != SCHEMA:
        raise ValueError("incompatible benchmark schema")
    previous = {}
    for row in report["results"]:
        key = row["stage"], row["workload"], row["n"]
        if key in previous or not math.isfinite(row["median_ns"]) or row["median_ns"] <= 0:
            raise ValueError("duplicate case or invalid baseline median")
        previous[key] = row
    if not previous:
        raise ValueError("empty baseline")
    return previous


def ratio(row, old):
    if old is None:
        return None
    if old["fixture_sha256"] != row["fixture_sha256"]:
        raise ValueError("cannot compare different fixture contents")
    return row["median_ns"]/old["median_ns"]


def display(row):
    def fmt(v):
        return "-" if v is None else f"{v:.2f}"
    print(f"{row['stage']:9} {row['workload']:10} {row['n']:6} " +
          " ".join(f"{fmt(row[k]/1000 if row[k] is not None else None):>10}"
                   for k in ("median_ns", "min_ns", "max_ns", "stdev_ns")) +
          f" {row['declarations_s']:11.0f} {row['bytes_s']/1e6:8.2f}"
          f" {row['peak_bytes']:10} {row['allocation_calls']:5}"
          f" {fmt(row['scale']):>7} {fmt(row['vs_baseline']):>7}", flush=True)


def run(args):
    if args.compare and args.output.resolve() == args.compare.resolve():
        raise ValueError("choose a different output path to preserve the baseline")
    baseline = read_baseline(args.compare)
    sizes = list(SIZES if args.full else SIZES[:2])
    if args.stress:
        sizes.append(100000)
    stages = args.stages or STAGES
    reps = args.repetitions or (7 if args.full else 3)
    workloads = args.workloads or WORKLOADS
    metadata = environment()
    rows, last = [], {}
    with tempfile.TemporaryDirectory(prefix="arken-bench-") as folder:
        folder = Path(folder)
        binaries, build_info = build(folder)
        print(f"{build_info['version']} | {metadata['cpu']} | {args.warmups} warmups, {reps} samples")
        print("stage     workload        N  median_us     min_us     max_us      sd_us"
              "      decl/s     MB/s     peak_B calls   scale    vs_x")
        for workload in workloads:
            for n in sizes:
                fixture = generate(workload, n)
                paths = []
                for i, source in enumerate(fixture.sources):
                    path = folder / f"{i}.ark"
                    path.write_bytes(source)
                    paths.append(path)
                fingerprint = hashlib.sha256(b"\0".join(fixture.sources)).hexdigest()
                for stage in stages:
                    row = {"stage": stage, "workload": workload, "n": n,
                           "fixture_sha256": fingerprint}
                    row.update(measure(binaries, paths, stage, fixture, n, args.warmups, reps))
                    prev = last.get((stage, workload))
                    row["scale"] = row["median_ns"]/prev["median_ns"] if prev else None
                    row["previous_n"] = prev["n"] if prev else None
                    last[stage, workload] = row
                    row["vs_baseline"] = ratio(row, baseline.get((stage, workload, n)))
                    rows.append(row)
                    display(row)
    if baseline and not any(row["vs_baseline"] for row in rows):
        raise ValueError("no matching baseline cases")
    report = {"schema": SCHEMA, "environment": metadata, "build": build_info,
              "warmups": args.warmups, "repetitions": reps,
              "baseline": str(args.compare) if args.compare else None, "results": rows}
    args.output.parent.mkdir(exist_ok=True, parents=True)
    args.output.write_text(json.dumps(report, indent=2, allow_nan=False)+"\n", encoding="utf-8")
    print(f"Validated {len(rows)} cases. JSON: {args.output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--quick", action="store_true", help="10 and 100 declarations (default)")
    mode.add_argument("--full", action="store_true", help="all sizes through 10,000")
    parser.add_argument("--stress", action="store_true", help="also run 100,000 declarations")
    for stage in STAGES:
        parser.add_argument("--"+stage, dest="stages", action="append_const", const=stage)
    parser.add_argument("--workload", dest="workloads", action="append", choices=WORKLOADS)
    parser.add_argument("--warmups", type=int, default=2)
    parser.add_argument("--repetitions", type=int)
    parser.add_argument("--compare", type=Path, metavar="BASELINE_JSON")
    parser.add_argument("--output", type=Path, default=HERE/"results/latest.json")
    args = parser.parse_args()
    for count in (args.warmups, args.repetitions):
        if count is not None and not 1 <= count <= 1000000:
            parser.error("iteration counts must be between 1 and 1000000")
    for selection in (args.stages, args.workloads):
        if selection and len(set(selection)) != len(selection):
            parser.error("duplicate stage or workload")
    try:
        run(args)
    except subprocess.CalledProcessError as exc:
        parser.exit(1, f"{exc}\n{exc.stderr or ''}")
    except (ValueError, OSError, RuntimeError, KeyError, TypeError) as exc:
        parser.exit(1, f"benchmark error: {exc}\n")


if __name__ == "__main__":
    main()
