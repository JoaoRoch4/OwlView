"""Where things are, and running a tool without touching the MCP's stdio."""

from __future__ import annotations

import shutil
import subprocess
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / ".cache" / "docmcp"


class DocError(Exception):
    """A refusal or failure the client should read as it is."""


@dataclass(frozen=True)
class Result:
    """A finished command."""

    code: int
    out: str

    @property
    def ok(self) -> bool:
        """True when it exited with 0."""
        return self.code == 0


def run(cmd: list[str], timeout: float = 60, cwd: Path = ROOT) -> Result:
    """cmd's exit code and output (stdout and stderr together); stdin is
    closed, so a child never reads the server's JSON-RPC stream."""
    try:
        done = subprocess.run(cmd, cwd=cwd, stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True,
                              timeout=timeout, check=False)
    except FileNotFoundError:
        return Result(127, f"{cmd[0]}: not found")
    except subprocess.TimeoutExpired:
        return Result(124, f"{cmd[0]}: timed out after {timeout:.0f} s")
    return Result(done.returncode, done.stdout)


def on_phone() -> bool:
    """True in the phone's container, where `native` reaches Termux."""
    return shutil.which("native") is not None


def tracked(*patterns: str) -> list[str]:
    """The files git tracks under patterns (paths from the root)."""
    found = run(["git", "ls-files", "--", *patterns])
    if not found.ok:
        raise DocError(f"git ls-files failed: {found.out.strip()}")
    return found.out.split()
