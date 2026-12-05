#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the Uncharted 2 hybrid or native validation scenario on Windows."""

import argparse
from collections import deque
from contextlib import nullcontext
import msvcrt
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
RUNS = ROOT / "out" / "test-runs"
sys.path.insert(0, str(ROOT / "launcher"))

from uncharted_launcher import APP_DEFAULTS, CONFIG_FILE, GameJob, game_environment, load_json

SELF_TEST = re.compile(r"^\[U2 SelfTest\] PASSED: [1-9]\d* native C functions")
FULL_BODY = re.compile(r"^\[U2 EngineTest\] PASSED: [1-9]\d* DC detours survived")
ENGINE_TEST = re.compile(r"^\[U2 EngineTest\] PASSED: ([1-9]\d*)/\1 functional")
FAILURE = re.compile(
    r"Guest fault|\bHALT:|\bFault:|\bassertion\b.*\bfailed\b|"
    r"assertions failed in unit tests|\[U2 (?:SelfTest|EngineTest)\] (?:FAILED|FATAL)",
    re.IGNORECASE,
)

# The child waits for containment before it can launch the game or its launcher.
START_IN_JOB = (
    "import subprocess,sys; "
    "sys.exit(subprocess.call(sys.argv[1:], stdin=subprocess.DEVNULL) "
    "if sys.stdin.buffer.read(1) == b'1' else 1)"
)


def hybrid_environment(args, run_dir):
    settings = {**APP_DEFAULTS, **load_json(CONFIG_FILE, {})}
    # game_environment generates input.ini via the parent's environment.
    previous_input = os.environ.get("BB_INPUT_CONFIG")
    os.environ["BB_INPUT_CONFIG"] = str(run_dir / "input.ini")
    try:
        env = game_environment(settings, start="u2")
    finally:
        if previous_input is None:
            del os.environ["BB_INPUT_CONFIG"]
        else:
            os.environ["BB_INPUT_CONFIG"] = previous_input
    env["BB_INPUT_CONFIG"] = str(run_dir / "input.ini")
    env["BB_EXE"] = "u2"
    env.update({key: value for key, value in os.environ.items() if key.startswith("BB_U2_")})
    env["BB_U2_SELFTEST"] = "0" if args.diagnostic else "1"
    env["BB_PROBE"] = str(select_binary("bb-probe.exe", env.get("BB_PROBE")))
    if args.modules:
        env["BB_U2_MODULES"] = args.modules
    return env


def select_binary(name, override=None):
    if override:
        path = Path(override).resolve()
        if not path.is_file():
            raise FileNotFoundError(path)
        return path
    for folder in (ROOT / "out" / "gpu", ROOT / "out"):
        path = folder / name
        if path.is_file():
            return path
    raise FileNotFoundError(f"{name}: compilez la cible avec scratch/build_msys2.ps1")


def read_log(stream, pending, final=False):
    data = pending + stream.read()
    lines = data.split(b"\n")
    pending = lines.pop()
    if final and pending:
        lines.append(pending)
        pending = b""
    return [line.decode("utf-8", errors="replace").strip() for line in lines], pending


def run_scenario(command, env, log, required, deadline_seconds, stop_after_markers=None):
    matches = {}
    recent = deque(maxlen=8)
    pending = b""
    failure = None
    reached_at = None
    with log.open("wb") as output, log.open("rb") as stream:
        proc = subprocess.Popen(
            [sys.executable, "-c", START_IN_JOB, *map(str, command)],
            cwd=ROOT, env=env, stdin=subprocess.PIPE, stdout=output, stderr=subprocess.STDOUT,
        )
        job = None
        try:
            job = GameJob(proc)
            if not job.assigned:
                raise OSError("Impossible d'isoler le processus dans un job Windows")
            proc.stdin.write(b"1")
            proc.stdin.close()
            started = time.monotonic()
            while True:
                child_exit = proc.poll()
                lines, pending = read_log(stream, pending, final=child_exit is not None)
                for line in lines:
                    recent.append(line)
                    if failure is None and FAILURE.search(line):
                        failure = line
                    for label, pattern in required.items():
                        if label not in matches and pattern.search(line):
                            matches[label] = line
                now = time.monotonic()
                if child_exit is not None:
                    reason = f"sortie {child_exit}"
                    code = child_exit
                    break
                if failure and stop_after_markers is not None:
                    reason, code = "erreur dans le journal", 1
                    break
                if len(matches) == len(required) and stop_after_markers is not None:
                    if reached_at is None:
                        reached_at = now
                    if now - reached_at >= stop_after_markers:
                        child_exit = proc.poll()
                        if child_exit is None:
                            reason, code = "marqueurs observés, arrêt du scénario", 0
                        else:
                            reason, code = f"sortie {child_exit}", child_exit
                        break
                if now - started >= deadline_seconds:
                    reason, code = "délai maximal atteint", 1
                    break
                time.sleep(0.1)
        finally:
            proc.stdin.close()
            try:
                if job and job.assigned:
                    if not job.terminate():
                        raise OSError("Impossible d'arrêter le job de validation")
                elif proc.poll() is None:
                    proc.kill()
                proc.wait(timeout=5)
            finally:
                if job:
                    job.close()

        # A fault can arrive between the last live read and termination.
        lines, _ = read_log(stream, pending, final=True)
        recent.extend(lines)
        if failure is None:
            failure = next((line for line in lines if FAILURE.search(line)), None)

    missing = [label for label in required if label not in matches]
    if failure or missing:
        code = code or 1
    for label, line in matches.items():
        print(f"[{label}] {line[:300]}")
    print(f"[{'PASS' if code == 0 else 'FAIL'}] {reason}")
    if missing:
        print("Marqueurs absents : " + ", ".join(missing))
    if failure:
        print(f"Première erreur : {failure[:500]}")
    if code:
        for line in recent:
            print(f"  {line[:300]}")
    return code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("hybrid", "native"))
    parser.add_argument("seconds", type=int)
    parser.add_argument("--modules")
    parser.add_argument("--expect", action="append", default=[], help="marqueur littéral")
    parser.add_argument("--diagnostic", action="store_true", help="hybride sans suites, exige --expect")
    parser.add_argument("--observe-seconds", type=float, default=0.5)
    parser.add_argument("--display", type=int, default=1)
    parser.add_argument("--game")
    parser.add_argument("--elf")
    parser.add_argument("--capture", action="store_true")
    args = parser.parse_args()
    if args.seconds <= 0 or args.observe_seconds < 0 or any(not text for text in args.expect):
        parser.error("durée positive et marqueurs non vides requis")
    if args.diagnostic and (args.mode != "hybrid" or not args.expect):
        parser.error("--diagnostic exige le mode hybrid et au moins un --expect")

    RUNS.mkdir(parents=True, exist_ok=True)
    run_dir = Path(tempfile.mkdtemp(prefix=f"{args.mode}-", dir=RUNS))
    log = run_dir / "runtime.log"
    print(f"Journal : {log}", flush=True)
    required = {}
    if args.mode == "hybrid":
        # The launcher still shares prepared assets, caches and saves across runs.
        with (RUNS / "hybrid.lock").open("a+b") as lock:
            try:
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            except OSError as exc:
                raise OSError("Une validation hybride est déjà en cours") from exc
            env = hybrid_environment(args, run_dir)
            if not args.diagnostic:
                required.update(SelfTest=SELF_TEST, FullBody=FULL_BODY, EngineTest=ENGINE_TEST)
            required.update({f"Attendu {text}": re.compile(re.escape(text)) for text in args.expect})
            print(f"Binaire : {env['BB_PROBE']}", flush=True)
            return run_scenario(
                [sys.executable, ROOT / "run.py"], env, log, required,
                args.seconds, stop_after_markers=args.observe_seconds,
            )

    env = dict(os.environ)
    clang64 = Path(env.get("MSYS2_ROOT", r"C:\msys64")) / "clang64" / "bin"
    env["PATH"] = f"{clang64}{os.pathsep}{env.get('PATH', '')}"
    binary = select_binary("uncharted2-native.exe")
    settings = load_json(CONFIG_FILE, APP_DEFAULTS)
    game = args.game or env.get("BB_GAME_DIR") or settings.get("game_dir")
    elf = Path(args.elf or env.get("BB_NATIVE_ELF") or ROOT / "out" / "big2" / "eboot.elf").resolve()
    if not game or not Path(game).is_dir():
        raise FileNotFoundError("Indiquez le dossier du jeu avec -Game")
    if not elf.is_file():
        raise FileNotFoundError(elf)
    required.update(EngineTest=ENGINE_TEST)
    required.update({f"Attendu {text}": re.compile(re.escape(text)) for text in args.expect})
    if args.capture:
        env["BB_NATIVE_CAPTURE"] = str(run_dir / "framebuffer.bmp")
    capture = env.get("BB_NATIVE_CAPTURE")
    if capture:
        required["Framebuffer"] = re.compile(r"framebuffer capture saved:")
    print(f"Binaire : {binary}", flush=True)
    if capture:
        print(f"Framebuffer : {capture}", flush=True)
    return run_scenario(
        [binary, "--game", Path(game).resolve(), "--elf", elf, "--display", args.display,
         "--timeout", args.seconds],
        env, log, required, args.seconds + 30,
    )


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, subprocess.SubprocessError) as exc:
        print(f"[FAIL] {exc}", file=sys.stderr)
        sys.exit(1)
