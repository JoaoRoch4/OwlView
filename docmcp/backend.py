"""Which index docmcp answers from: the code index's database (codeindex/)
or Doxygen's XML, and why. The database wins whenever there is one, old
or not; an old one is brought up to date first when that is cheap
(codeindex.ensure), and otherwise answers as it is, saying why. Kept out
of server.py so the tests run without the mcp package."""

from __future__ import annotations

import os

from . import codeindex, repo
from .repo import DocError

CODEINDEX = "codeindex"
DOXYGEN = "doxygen"
# DOCMCP_BACKEND=doxygen answers from Doxygen whatever there is.
FORCE = "DOCMCP_BACKEND"


def phone_hot() -> bool:
    """True when the phone says it is hot (buildmcp's check: the thermal
    status or the battery); never asked on the PC, where it can't be."""
    if not repo.on_phone():
        return False
    try:
        from buildmcp import phone
        problems = phone.state().problems
    except Exception:  # noqa: BLE001 - an unknown heat is not a hot phone.
        return False
    return any("hot" in problem for problem in problems)


def choose() -> tuple[str, str]:
    """(backend, why): "codeindex" or "doxygen", in this order:
    DOCMCP_BACKEND=doxygen; no database (Doxygen until the first
    `codeindex index`); a current database; an old one on a hot phone, or
    one ensure() won't or can't bring up to date (it answers as it is);
    an old one ensure() just indexed again."""
    if os.environ.get(FORCE, "").strip().lower() == DOXYGEN:
        return DOXYGEN, f"{FORCE}=doxygen"
    if not codeindex.DB.is_file():
        if codeindex.binary() is None:
            return DOXYGEN, "codeindex not built"
        return DOXYGEN, "no index yet: run codeindex index"
    stale = codeindex.why_stale()
    if stale is None:
        return CODEINDEX, "current"
    if phone_hot():
        return CODEINDEX, f"stale ({stale}): phone hot, not indexing"
    try:
        made = codeindex.ensure()
    except codeindex.Skipped as skipped:
        return CODEINDEX, str(skipped)
    except DocError as error:
        return CODEINDEX, f"stale ({stale}): {error}"
    if made is None:
        return CODEINDEX, "current"
    return CODEINDEX, f"indexed again ({made})"
