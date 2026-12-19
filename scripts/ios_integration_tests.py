#!/usr/bin/env python3
"""Runs the example's integration tests on an iOS simulator.

Usage: ios_integration_tests.py <simulator udid>, from the example directory.

Flutter launches the app before it starts reading the simulator's log, and then
waits without a limit for the line with the debug address. On a busy machine
that line can be gone before the log is read, and the run hangs. This script
starts the run again when nothing follows the Xcode build. A test that fails,
or that hangs once the tests have started, is never repeated.
"""
import os
import signal
import subprocess
import sys
import threading

BUILD_DONE = "Xcode build done"
LAUNCH_LIMIT_SECONDS = 180
ATTEMPTS = 3


class Run:
    """One run of the tests, stopped when the app's launch goes unnoticed."""

    def __init__(self, udid):
        self.missed_launch = False
        self.process = subprocess.Popen(
            ["flutter", "test", "integration_test", "-d", udid],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            start_new_session=True,
        )
        self.timer = threading.Timer(LAUNCH_LIMIT_SECONDS, self.stop)
        self.timer.daemon = True

    def stop(self):
        self.missed_launch = True
        os.killpg(self.process.pid, signal.SIGKILL)

    def wait(self):
        built = False
        for line in self.process.stdout:
            print(line, end="", flush=True)
            if built and line.strip():
                self.timer.cancel()
            if BUILD_DONE in line and not built:
                built = True
                self.timer.start()
        code = self.process.wait()
        self.timer.cancel()
        return code


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: ios_integration_tests.py <simulator udid>")
    for attempt in range(1, ATTEMPTS + 1):
        run = Run(sys.argv[1])
        code = run.wait()
        if not run.missed_launch:
            sys.exit(code)
        print(f"Attempt {attempt} of {ATTEMPTS}: Flutter missed the app's launch.", flush=True)
    sys.exit("Flutter missed the app's launch every time.")


if __name__ == "__main__":
    main()
