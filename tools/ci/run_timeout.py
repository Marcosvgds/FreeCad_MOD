# SPDX-License-Identifier: LGPL-2.1-or-later
"""Run a command with a time limit, portably (macOS has no `timeout`).

Usage: python run_timeout.py SECONDS CMD [ARGS...]

On Windows, error dialogs (missing DLL, crash) are suppressed so a failure
returns an exit code instead of hanging on an invisible dialog. The child's
output goes straight to the log; on timeout the child is killed and the exit
code is 124, like coreutils `timeout`.
"""
import subprocess
import sys

secs = float(sys.argv[1])
cmd = sys.argv[2:]
if sys.platform == "win32":
    import ctypes
    # SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX
    ctypes.windll.kernel32.SetErrorMode(0x8003)
p = subprocess.Popen(cmd)
try:
    rc = p.wait(timeout=secs)
except subprocess.TimeoutExpired:
    p.kill()
    p.wait()
    print(f"run_timeout: killed after {secs:g}s: {cmd}", flush=True)
    sys.exit(124)
print(f"run_timeout: exit code {rc} ({rc & 0xffffffff:#x})", flush=True)
sys.exit(1 if rc else 0)
