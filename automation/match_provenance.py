#!/usr/bin/env python3
"""Which part of the harness actually produced each match?

WHY THIS EXISTS
    The harness has six ways to turn a stub into a matching function, and they
    cost wildly different amounts. A header shim lands a dozen functions in one
    build cycle for a few minutes of segment work; a fleet model burns roughly
    ten minutes of wall clock per attempt and produces nothing 91% of the time;
    the permuter can hold four cores for hours. Until now nothing measured
    which of them the 189 matches actually came from, so every decision about
    where to spend effort was made on impression.

    `provenance_check.py` answers a DIFFERENT question -- how similar a body is
    to upstream's -- and deliberately says nothing about who wrote it here.

WHAT COUNTS AS A SOURCE
    upstream-harvest  a body the UPSTREAM project had already decompiled,
                   copied in and verified here. Not generated, not derived, not
                   searched for: found. It outranks every other source because
                   crediting this fork's machinery for it would be the largest
                   overstatement available, and the honest answer to "what did
                   the automation produce" needs these subtracted first.
    shim-segment   a shared header adopted with splat .data/.bss segment work.
                   The expensive, high-yield engineering: one shim retires many
                   stubs at once.
    shim-header    a body copied or relocated verbatim from a shared header
                   that needed no segment surgery.
    transplant     transplant.py moved a twin's body in mechanically, applied,
                   built and verified it. Tree-quality named C, but MACHINE
                   PLACED: no provenance comment, declarations injected at file
                   scope rather than where a human would put them. Task #81 is
                   the annotation pass, and it needs these countable.
    twin-port      a body ported from a sibling overlay or the RIC twin, with
                   the divergences worked out BY HAND.
    permuter       decomp-permuter searched an existing compiling body to a
                   score of 0.
    hand-derived   the body was derived from the target assembly and the
                   compile/byte oracle by hand, with no donor body and no
                   permuter contribution to the final match. This is the
                   neutral label for asm-led work by any agent, not just
                   Claude.
    model-fleet    an OpenCode or llama worker generated the C.
    claude-manual  written or repaired by hand/agent, including the cases where
                   a model's C was correct but needed a declaration fix. Kept
                   for the historical records that already use it; new asm-led
                   derivations should say `hand-derived` instead.
    unknown        the evidence does not support a claim. REPORTED, NOT HIDDEN.

    A match often has more than one contributor -- a model produces C, a human
    fixes one extern, the permuter closes the last 160 points. So each record
    gets ONE primary source (by the precedence in _PRECEDENCE, which orders by
    which step was decisive) and a set of contributors, and both are reported.

WHY SOME RECORDS CANNOT BE ATTRIBUTED
    `scheduler.py report` OVERWRITES the notes field. When a landing finishes it
    writes "build/us/BO6.BIN sha1=... verified", which destroys whatever method
    note was there before. Those records fall back to git and to claimed_by,
    and when neither resolves it they are counted as unknown rather than
    guessed at. The unknown count IS the finding: it measures how much history
    the overwrite has already eaten.

EVIDENCE, in the order it is trusted
    1. queue notes        explicit prose about how it was solved
    2. queue proof        the landing-time proof, read only when the note gives
                          no method (a later report can overwrite it)
    3. queue fields       claimed_by, iterations, best_score, tier_reached
    4. git                a commit whose subject NAMES the function (pickaxe on
                          the function name). A pickaxe hit can be a call-site
                          commit, so an unnamed subject is not evidence.
    5. source file        the shim include that makes the body reachable

STRICTLY READ-ONLY. Never edits sources, never builds, never touches the queue.

Usage:
    python3 automation/match_provenance.py
    python3 automation/match_provenance.py --detail        # per-function table
    python3 automation/match_provenance.py --source permuter
    python3 automation/match_provenance.py --unknown       # only the gaps
    python3 automation/match_provenance.py --no-git        # skip git (faster)
    python3 automation/match_provenance.py --json out.json
    python3 automation/match_provenance.py --self-test
"""
from __future__ import annotations

import argparse
import inspect
import json
import os
import re
import concurrent.futures as cf
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
QUEUE = Path(os.path.expanduser(
    os.environ.get("SOTN_QUEUE", "~/sotn-work/queue.jsonl")))

# ---------------------------------------------------------------- the sources

SOURCES = ("upstream-harvest", "shim-segment", "shim-header", "transplant",
           "twin-port", "permuter", "hand-derived", "claude-manual",
           "model-fleet", "unknown")

# Ordered by which step was DECISIVE, not by which happened first.
#
# The permuter outranks the model deliberately: when a model produced a body
# that scored 735 and the permuter drove it to 0, the search is what turned a
# near into a match, and counting it as a model win would overstate the fleet.
# Shims outrank everything because a shimmed function was never generated at
# all -- attributing it to whatever agent pressed the button would be pure
# fiction.
#
# `transplant` outranks `twin-port` and sits beside the shims: like a shim, the
# body was never generated, it was moved. It is kept SEPARATE from twin-port
# because the two need different follow-up. A twin-port had its divergences
# worked out by hand and reads like tree code; a transplant is machine-placed,
# carries worker-injected declarations at file scope, and has never had an
# annotation pass. Task #81 is that pass, and it cannot be scoped if the two
# are counted together.
#
# `upstream-harvest` outranks EVERYTHING, including the shims. A harvested body
# was not generated here, not derived here, and not searched for here: it was
# already decompiled by the upstream project and copied in. Crediting any part
# of this fork's machinery for it would be the largest overstatement available,
# and the honest number for "what did the automation produce" depends on these
# being subtracted first.
#
# `hand-derived` sits beside `claude-manual`, after the permuter: a search that
# actually drove a body to zero is still the decisive step. The exception is an
# explicit METHOD= token, which is the record's own declaration and outranks
# this table entirely (see explicit_sources()).
_PRECEDENCE = ("upstream-harvest", "shim-segment", "shim-header", "transplant",
               "twin-port", "permuter", "hand-derived", "claude-manual",
               "model-fleet", "unknown")

# Every pattern below was read off real queue notes on 2026-08-03, not
# invented. Keep them anchored to phrases the harness and its operators
# actually write, and prefer a miss (-> unknown) over a loose match.
_PATTERNS = (
    # (source, compiled regex, why this phrase means that source)
    # FIRST, because it outranks everything and its evidence is unambiguous.
    # upstream_harvest.py copies a body that upstream already decompiled, and
    # every such note carries METHOD=UPSTREAM-HARVEST plus the upstream ref it
    # came from. Added the same day the method was first used, so that no
    # harvested function ever lands in `unknown` -- which is exactly what
    # happened to the first two transplants before the transplant pattern was
    # added, and the lesson is to register the method WITH the method.
    ("upstream-harvest", re.compile(
        r"METHOD=UPSTREAM-HARVEST|\bUPSTREAM_OVERLAY_HARVEST\b|"
        r"\bupstream[- ]harvest\w*\b|"
        r"\bfrom upstream/master\b|\bharvested from upstream\b", re.I)),
    ("shim-segment", re.compile(
        r"\bshimmed via\b|\bsplat \.data\b|\badded \.data\b|\.bss segment|"
        r"\bsegment work\b|\bdata split at\b", re.I)),
    ("shim-header", re.compile(
        r"verbatim (copy|from)|copied (the )?body|relocated (body )?verbatim|"
        r"\brelocated verbatim\b|adopted shared body|"
        r"\bcopied body from\b|shared body from|"
        # The giant-bro and room-entity shims write "Body at <header>:<line>
        # via the giant-bro shim (#67)". None of the phrases above matched, so
        # the note's own statement of method fell through to `unknown` the
        # moment the batch commit subject stopped counting for it.
        r"\bvia the [\w-]+ shim\b|\bshim \(#\d+\)|"
        r"\ba shared implementation\b|\bBody at\s+\S+\.h\b|"
        # The RNO0 create_entity proofs say "after copying verbatim body from
        # src/st/create_entity.h into src/st/rno0/create_entity.c". The older
        # alternatives cover "verbatim copy" and "copied body", not the
        # "verbatim body from" word order, so those records fell through even
        # though their proof named the header outright.
        r"\bverbatim body from\b|\bbody copied from\b|"
        # StepTowards states "removed `static` from header body ... body
        # otherwise verbatim". PrimDecreaseBrightness states that
        # "prim_helpers.h has two bodies" and which one the target uses. Both
        # name a header as the body's home without using any earlier phrase.
        r"\bheader body\b|\bbody otherwise verbatim\b|"
        r"\b\S+\.h has \w+ bodies\b", re.I)),
    # THE TOOL'S OWN NAME WAS MISSING. transplant.py produces these matches and
    # writes "METHOD=TRANSPLANT-AUTO (not fleet)" into the note, and nothing
    # here matched the word. Measured 2026-08-10: func_us_801D3700_from_are and
    # func_us_801D1388_from_are both landed in `unknown` -- the first carrying a
    # note written expressly to say how it was made.
    ("transplant", re.compile(
        r"\btransplant\w*\b|METHOD=TRANSPLANT", re.I)),
    ("twin-port", re.compile(
        # `_from_<overlay>` GENERALISED. This enumerated from_bo0 and from_no4
        # by hand, so from_are, from_no0 and from_rcen -- all live in the queue
        # -- fell through. A hand-kept list of a naming convention's instances
        # drifts the moment the convention is used again.
        #
        # `matched from <file>.c` and `adapting ... from <file>.c` are how the
        # BO6 RIC twins record themselves. They name a donor C file, which is
        # what twin-port means; "matched from the asm" would not match because
        # it names no `.c` donor.
        r"\bported from\b|\bmirrored\b|\btwin\b|\b_from_[a-z][a-z0-9]*\b|"
        r"sibling overlay|\bstructural donor\b|"
        r"\bmatched from\s+\S+\.c\b|"
        r"\badapt(?:ed|ing)\b[^.;|]{0,120}\bfrom\s+\S+\.c\b|"
        r"\badapt(?:ed|ing)\s+\S+\.c\b", re.I)),
    # Asm-led derivation. The note has to say the body came from the target
    # assembly (or that it is hand-derived); a donor mention alone is not
    # enough, because that is what twin-port is for.
    ("hand-derived", re.compile(
        r"\bhand[- ]derived\b|\bhand[- ]authored\b|"
        r"\bbody derived from\b|\bderived directly from\b|"
        r"\bno donor body\b", re.I)),
    ("permuter", re.compile(
        r"\bpermuter\b|seed promotion|\bscore-\d+ base\b|"
        r"\bpromoted to\b|iterations?\b.*\bscore 0\b", re.I)),
    ("claude-manual", re.compile(
        # `hand-\w+` was removed: it matched `hand-derived`, `hand-authored`
        # and `hand-authoring`, so asm-led work collected a legacy
        # claude-manual contributor it never earned. The six historical
        # claude-manual records each carry one of the phrases below or an
        # explicit METHOD=CLAUDE-MANUAL token.
        r"\bwrote per proposal\b|\bper patch note\b|"
        r"the model'?s C was\b|\bfixed by declaring\b|\bmanually\b|"
        r"\bwrote the body\b|\bre-derived\b", re.I)),
    ("model-fleet", re.compile(
        r"\bmodel produced\b|\bmatched first try\b|\battempt \d+\b|"
        r"\blow-confidence patch\b|\bgeneration errors\b", re.I)),
)

# Explicit METHOD= tokens are the record's own declaration of how the body was
# produced. They outrank every inferred signal, including `iterations`: a
# record that says METHOD=HAND-DERIVED is not a permuter match merely because a
# permuter once ran on an earlier seed. The queue is the provenance index, so
# the record gets to state its method in a form no prose heuristic can invert.
_METHOD_TOKEN = re.compile(r"\bMETHOD\s*=\s*([A-Za-z][A-Za-z0-9_-]*)", re.I)
_METHOD_ALIASES = {
    "UPSTREAM-HARVEST": "upstream-harvest",
    "SHIM-SEGMENT": "shim-segment",
    "SHIM-HEADER": "shim-header",
    "TRANSPLANT": "transplant",
    "TRANSPLANT-AUTO": "transplant",
    "TWIN-PORT": "twin-port",
    "PERMUTER": "permuter",
    "HAND-DERIVED": "hand-derived",
    "HAND-AUTHORED": "hand-derived",
    "CLAUDE-MANUAL": "claude-manual",
    "MODEL-FLEET": "model-fleet",
}


def explicit_sources(note: str) -> set[str]:
    """Sources named by an explicit METHOD= token in the note."""
    if not note:
        return set()
    out = set()
    for token in _METHOD_TOKEN.findall(note):
        src = _METHOD_ALIASES.get(token.upper())
        if src:
            out.add(src)
    return out


# "no permuter", "permuter retired" and "PERMUTER_EXHAUSTED" say the search did
# NOT produce this match. Matching the bare word counted those as permuter
# evidence, which is the exact inversion of the note. Strip the negated phrase
# before the permuter pattern sees it; a positive mention elsewhere still
# counts. The same applies to a model attempt that produced nothing.
_PERMUTER_NEGATED = re.compile(
    r"\b(?:no|without|not(?:\s+the)?|never)\s+(?:further\s+)?permuter\b|"
    r"\bpermuter\b[^.;|]{0,60}\b(?:retired|exhausted|failed|did not|"
    r"never|no improvement)\b|"
    r"\bPERMUTER_EXHAUSTED\b",
    re.I)
_MODEL_NEGATED = re.compile(
    r"\bmodel produced no\b|\bno model body\b|\bno model candidate\b|"
    r"\bmodel did not\b|\bmodel never\b",
    re.I)


def _strip_negated(note: str) -> str:
    """Remove phrases that say a method did not produce this match."""
    note = _PERMUTER_NEGATED.sub(" ", note)
    return _MODEL_NEGATED.sub(" ", note)


def classify_note(note: str) -> set[str]:
    """Every source the note gives positive evidence for."""
    if not note:
        return set()
    explicit = explicit_sources(note)
    found = {src for src, rx in _PATTERNS
             if rx.search(_strip_negated(note))}
    # An explicit hand or twin declaration is the record's answer to "how did
    # this body get here". A permuter that ran earlier is history, not a
    # contributor to the final match, so do not let it back in.
    if explicit & {"hand-derived", "twin-port"}:
        found.discard("permuter")
    return explicit | found


# A note that is ONLY a build proof carries no method information at all. It is
# what scheduler.py writes when a landing succeeds, and it overwrote whatever
# was there. Detecting it explicitly keeps these out of `unknown-blank`, which
# is a different failure: blank means nothing was ever recorded, overwritten
# means something was and is gone.
_PROOF_ONLY = re.compile(
    r"^\s*build/\S+\.BIN sha1=[0-9a-f]{40} verified[^|]*$", re.I)
_VERIFY_ONLY = re.compile(
    r"^\s*(already present in src/|verified \d+/\d+ checksum)", re.I)


def note_is_proof_only(note: str) -> bool:
    """True when the note is a build receipt that replaced the method note."""
    if not note:
        return False
    return bool(_PROOF_ONLY.match(note.strip())
                or _VERIFY_ONLY.match(note.strip()))


# claimed_by tells WHO ran it. Worker names come from fleet_start; the
# supervisor and manual sessions use their own. This is weaker evidence than a
# note -- a fleet worker can claim a record whose body ends up hand-written --
# so it only ever ADDS a contributor, and only decides the primary source when
# nothing else did.
_CLAIM_FLEET = re.compile(r"^(fleet|worker)-", re.I)
_CLAIM_PERMUTER = re.compile(r"permuter|supervisor", re.I)
_CLAIM_MANUAL = re.compile(r"claude|agent|manual|manual-|kenichi", re.I)


def classify_claim(claimed_by: str) -> set[str]:
    if not claimed_by:
        return set()
    if _CLAIM_PERMUTER.search(claimed_by):
        return {"permuter"}
    if _CLAIM_FLEET.match(claimed_by):
        return {"model-fleet"}
    if _CLAIM_MANUAL.search(claimed_by):
        return {"claude-manual"}
    return set()


def classify_fields(rec: dict) -> set[str]:
    """Structural evidence that does not depend on anyone writing prose.

    `iterations` is only ever set by the permuter loop, so a positive count is
    hard evidence the search RAN on this function regardless of what the note
    says or whether it was later overwritten. It is not evidence the search
    produced the final match: a seed can be tried, abandoned, and the body
    then derived from assembly by hand. attribute() therefore lets an explicit
    METHOD= declaration suppress this contributor.
    """
    out = set()
    try:
        if int(rec.get("iterations") or 0) > 0:
            out.add("permuter")
    except (TypeError, ValueError):
        pass
    return out


# ------------------------------------------------------------------ git layer

def git_introduced(fn: str, timeout: int = 20) -> tuple[str, str]:
    """(commit subject, author) for the last commit that touched `fn(`.

    Pickaxe on the function NAME with -S, which finds commits that changed the
    number of occurrences of the string. That is NOT the same as the commit
    that introduced the definition: adding a call site changes the count too,
    which is why `classify_commit` refuses a subject that does not name the
    function. Falls back to ("", "") rather than raising: git being slow or
    unavailable must degrade this report, not break it.
    """
    if not re.fullmatch(r"[A-Za-z_]\w*", fn or ""):
        return "", ""
    # %x09 (a TAB), not a literal NUL. `--format=%s\x00%an` put a real zero
    # byte in argv, and execve() cannot carry one: every call raised
    # ValueError: embedded null byte before git ever ran. It survived review
    # because both self-tests passed names that return early, so the
    # subprocess line was never once executed. git expands %x09 itself, so the
    # separator reaches the output without ever being a NUL in our argv.
    SEP = "\t"
    try:
        r = subprocess.run(
            ["git", "log", "-1", "--diff-filter=M", f"-S{fn}(",
             "--format=%s%x09%an", "--", "src"],
            cwd=str(REPO), capture_output=True, text=True, timeout=timeout)
    except (OSError, subprocess.SubprocessError, ValueError):
        return "", ""
    if r.returncode != 0 or not (r.stdout or "").strip():
        return "", ""
    head = r.stdout.strip().splitlines()[0]
    subj, _, author = head.partition(SEP)
    return subj.strip(), author.strip()


_COMMIT_PATTERNS = (
    ("shim-segment", re.compile(r"\bsegment\w*\b|\bsplat\b|\.bss\b", re.I)),
    ("shim-header", re.compile(r"\bshim\w*\b|\bshared header\b", re.I)),
    # `harvest` was mapped to shim-header. A commit that says it harvested an
    # upstream body is not a header shim; it is an upstream harvest, and that
    # label outranks every other source.
    ("upstream-harvest", re.compile(r"\bharvest\w*\b|\bupstream\b", re.I)),
    ("permuter", re.compile(r"\bpermuter\b", re.I)),
    ("twin-port", re.compile(r"\btwin\b|\bport\w*\b|\bmirror\w*\b", re.I)),
)


def classify_commit(subject: str, function: str = "") -> set[str]:
    """Method evidence from a commit subject, scoped to one function.

    A batch commit describes several landings in one subject. Applying a
    method word from that subject to every function the commit introduced
    credits work the subject never named: commit 5d62e0120 says one function
    "stays one instruction off until the permuter closes it", and that clause
    was being read as permuter evidence for the nine donor ports that landed
    alongside it. Only a subject that names the function can speak for it.

    The pickaxe behind `git_introduced` is also weaker than its docstring
    claimed: `-S"fn("` finds the commit that changed the COUNT of `fn(`, which
    includes commits that merely added a call. Commit b6b9b76e5 ("harvest 3
    upstream bodies") changed `func_us_801B9ACC(` only because it called that
    function, so its subject says nothing about how 801B9ACC's body arrived.
    Requiring the subject to name the function is what keeps that call-site
    commit from speaking for it.
    """
    if not subject or not function or function not in subject:
        return set()
    return {src for src, rx in _COMMIT_PATTERNS if rx.search(subject)}


# --------------------------------------------------------------- the verdict

def attribute(rec: dict, subject: str = "", author: str = "") -> dict:
    """One record -> primary source, contributors, and the evidence used.

    Every returned verdict carries WHY, because an attribution nobody can check
    is worth as much as a guess.
    """
    note = (rec.get("notes") or "").strip()
    proof = (rec.get("proof") or "").strip()
    ev: list[str] = []

    explicit = explicit_sources(note)
    from_note = classify_note(note)
    if from_note:
        ev.append(f"notes: {', '.join(sorted(from_note))}")

    # The proof is written when the match lands and often states the method in
    # the same words a note would, but every later report overwrites it. It is
    # therefore weaker than the note and is read ONLY when the note yields no
    # method evidence. A note that does state a method always wins, even if a
    # stale proof disagrees. Real example recovered this way: the RNO0
    # create_entity and e_collect proofs say "after copying verbatim body from
    # src/st/create_entity.h into src/st/rno0/create_entity.c".
    from_proof: set[str] = set()
    if proof and not explicit and not from_note:
        explicit = explicit_sources(proof)
        from_proof = classify_note(proof)
        if from_proof:
            ev.append(f"proof: {', '.join(sorted(from_proof))}")

    from_fields = classify_fields(rec)
    # A record that declares its method has already answered the structural
    # question. A leftover iteration count means a seed was tried, not that it
    # produced the body that matched. The same applies when the note or proof
    # positively identifies a hand method and makes no permuter claim: the count
    # is history, and the declaration is the direct statement.
    from_method = from_note | from_proof
    if explicit or (from_method & {"hand-derived", "twin-port"}
                    and "permuter" not in from_method):
        from_fields.discard("permuter")
    if from_fields:
        ev.append(f"iterations={rec.get('iterations')}")
    from_claim = classify_claim(str(rec.get("claimed_by") or ""))
    if from_claim:
        ev.append(f"claimed_by={rec.get('claimed_by')}")
    from_commit = classify_commit(subject, str(rec.get("function") or ""))
    if from_commit:
        ev.append(f"commit: {subject[:60]}")

    if explicit:
        # The declaration is the whole evidence. The inferred sources above
        # are audit detail that did not decide this verdict, and printing them
        # beside a METHOD= token invites the reader to count them.
        ev = [f"METHOD={', '.join(sorted(explicit))}"]
        # Stale claims, batch commit subjects and abandoned attempts are
        # history, not contributors to the final body.
        contributors = set(explicit)
    else:
        contributors = (from_note | from_proof | from_fields | from_claim
                        | from_commit)
    overwritten = note_is_proof_only(note)

    # Notes and structure decide; claimed_by and the commit only break ties,
    # because "a fleet worker held this record" does not mean a model wrote the
    # body that finally matched. An explicit METHOD= token decides outright:
    # it is the record's own declaration, and no inferred signal may outvote
    # it. A proof stands in for the note when the note carries no method.
    strong = from_note | from_proof | from_fields
    if explicit:
        pool = explicit
    else:
        pool = strong or from_commit or from_claim
    primary = "unknown"
    for src in _PRECEDENCE:
        if src in pool:
            primary = src
            break

    return {
        "function": rec.get("function", ""),
        "id": rec.get("id", ""),
        "overlay": rec.get("overlay", ""),
        "primary": primary,
        "contributors": sorted(contributors),
        "evidence": ev,
        "note_overwritten": overwritten,
        "note": note[:200],
        "commit": subject[:100],
        "author": author,
    }


def load_queue(path: Path | None = None) -> list[dict]:
    p = path or QUEUE
    if not p.is_file():
        return []
    out = []
    for line in p.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            out.append(json.loads(line))
        except json.JSONDecodeError:
            continue
    return out


_GIT_CACHE = REPO / "automation" / "logs" / ".provenance-git-cache.json"


def _cache_load(head: str) -> dict:
    """Pickaxe results from a previous run, valid only for the same HEAD.

    Keyed on HEAD because the answer to "which commit introduced this body"
    cannot change while HEAD does not, and the whole cost of this report is
    re-deriving answers that were already correct yesterday.
    """
    try:
        blob = json.loads(_GIT_CACHE.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return blob.get("entries", {}) if blob.get("head") == head else {}


def _cache_save(head: str, entries: dict) -> None:
    try:
        _GIT_CACHE.parent.mkdir(parents=True, exist_ok=True)
        _GIT_CACHE.write_text(json.dumps({"head": head, "entries": entries}),
                              encoding="utf-8")
    except OSError:
        pass


def _head() -> str:
    try:
        r = subprocess.run(["git", "rev-parse", "HEAD"], cwd=str(REPO),
                           capture_output=True, text=True, timeout=20)
        return (r.stdout or "").strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def analyse(records: list[dict], use_git: bool = True,
            jobs: int = 8, progress: bool = False) -> list[dict]:
    """Attribute every matched record, optionally consulting git.

    THE GIT LAYER WAS THE WHOLE RUNTIME. One `git log -S` pickaxe per matched
    record, measured 2026-08-09 at 6.6s each against `-- src`, 198 records:
    about 22 minutes, sequential, with no progress output, which is
    indistinguishable from a hang. Reported as "it's taking a long time, I'm
    not sure it's working".

    Three changes, in order of how much they bought:
      - run them concurrently. subprocess releases the GIL, so this is
        threads, not processes, and the work is entirely in git.
      - cache by HEAD. A second run over an unchanged tree does no git at all.
      - print progress, so a slow run still looks alive.
    """
    todo = [r for r in records if r.get("status") == "matched"]
    subj_by_fn: dict[str, tuple[str, str]] = {}
    if use_git and todo:
        head = _head()
        cached = _cache_load(head)
        names = sorted({r.get("function", "") for r in todo} - {""})
        miss = [n for n in names if n not in cached]
        subj_by_fn = {n: tuple(cached[n]) for n in names if n in cached}
        if miss:
            done = 0
            with cf.ThreadPoolExecutor(max_workers=max(1, jobs)) as ex:
                futs = {ex.submit(git_introduced, n): n for n in miss}
                for f in cf.as_completed(futs):
                    n = futs[f]
                    try:
                        subj_by_fn[n] = f.result()
                    except Exception:                      # noqa: BLE001
                        subj_by_fn[n] = ("", "")
                    done += 1
                    if progress and done % 10 == 0:
                        print(f"  ... git {done}/{len(miss)}",
                              file=sys.stderr, flush=True)
            if head:
                _cache_save(head, {**cached,
                                   **{k: list(v) for k, v in subj_by_fn.items()}})
    out = []
    for rec in todo:
        subj, auth = subj_by_fn.get(rec.get("function", ""), ("", ""))
        out.append(attribute(rec, subj, auth))
    return out


# ------------------------------------------------------------------ reporting

def report(rows: list[dict], detail: bool = False) -> None:
    if not rows:
        print("No matched records found. Is SOTN_QUEUE pointing at the real "
              f"queue? Tried {QUEUE}")
        return

    n = len(rows)
    prim = Counter(r["primary"] for r in rows)
    print(f"\n{n} matched function(s)\n")
    print(f"{'source':16} {'count':>6} {'share':>7}   what it means")
    print("-" * 78)
    blurb = {
        "shim-segment": "shared header + splat segment work",
        "shim-header":  "body copied from a shared header",
        "transplant":   "transplant.py moved a twin body; NEEDS ANNOTATION",
        "twin-port":    "ported from a sibling overlay / RIC, by hand",
        "permuter":     "decomp-permuter search reached 0",
        "hand-derived": "body derived from the target assembly by hand",
        "model-fleet":  "an OpenCode or llama worker wrote it",
        "claude-manual": "written or repaired by hand",
        "unknown":      "evidence insufficient; NOT a guess",
    }
    for src in _PRECEDENCE:
        c = prim.get(src, 0)
        if not c:
            continue
        print(f"{src:16} {c:6d} {100.0*c/n:6.0f}%   {blurb.get(src,'')}")
    print("-" * 78)
    print(f"{'TOTAL':16} {n:6d}")

    # Contribution counts every source that touched a function, so a match the
    # model started and the permuter finished shows up under both. These sum to
    # more than the total on purpose.
    contrib = Counter()
    for r in rows:
        for c in r["contributors"]:
            contrib[c] += 1
    if contrib:
        print("\ncontributed to (a match can have several; these overlap)")
        for src, c in contrib.most_common():
            print(f"  {src:16} {c:5d}")

    over = [r for r in rows if r["note_overwritten"]]
    blank = [r for r in rows if not r["note"] and not r["note_overwritten"]]
    unk = [r for r in rows if r["primary"] == "unknown"]
    print(f"\n{len(unk)} unattributed ({100.0*len(unk)/n:.0f}%)")
    print(f"  {len(over)} had their method note OVERWRITTEN by a build receipt")
    print(f"  {len(blank)} never had a note at all")
    if over:
        print("\n  scheduler.py report replaces `notes` wholesale, so a "
              "landing\n  receipt erases how the function was solved. That is "
              "recoverable\n  going forward by appending rather than "
              "replacing; it is not\n  recoverable for the records above.")

    by_ovl = defaultdict(Counter)
    for r in rows:
        by_ovl[r["overlay"] or "?"][r["primary"]] += 1
    print("\nby overlay")
    hdr = [s for s in _PRECEDENCE if prim.get(s)]
    print(f"  {'overlay':14}" + "".join(f"{s[:11]:>13}" for s in hdr))
    for ovl, c in sorted(by_ovl.items(), key=lambda kv: -sum(kv[1].values())):
        print(f"  {ovl:14}" + "".join(f"{c.get(s,0):13d}" for s in hdr))

    if detail:
        print("\nper function")
        for r in sorted(rows, key=lambda r: (r["primary"], r["function"])):
            print(f"  {r['primary']:14} {r['function'][:38]:38} "
                  f"{'; '.join(r['evidence'])[:70]}")


# --------------------------------------------------------------- self-test

def self_test() -> int:
    fails = []

    def ck(cond, label, detail=""):
        print(("  ok   " if cond else "  FAIL ") + label
              + ("" if cond else "   " + detail))
        if not cond:
            fails.append(label)

    print("\nreal queue notes are classified the way a reader would")
    # Every string here is copied from an actual matched record.
    cases = [
        ("METHOD=UPSTREAM-HARVEST. Imported from upstream/master.",
         "upstream-harvest"),
        ("UPSTREAM_OVERLAY_HARVEST #241: selected target-local definition.",
         "upstream-harvest"),
        ("Verbatim copy from st_common.h:426-430.", "shim-header"),
        ("Relocated verbatim from giantbro_helpers.h, no changes needed.",
         "shim-header"),
        ("Copied body verbatim from sibling overlay src/st/no0/clock_room.c:65.",
         "shim-header"),
        ("Shimmed via src/st/e_medusa_head.h, .data e_medusa_head at 0x3354.",
         "shim-segment"),
        ("Ported from src/ric/pl_steps.c:RicStepFall.", "twin-port"),
        ("Mirrored matched original at src/st/no2_bg.h:114.", "twin-port"),
        ("Matched via permuter seed promotion 735->160->0.", "permuter"),
        ("Matched via double seed promotion 220->70->0 in 31 iterations.",
         "permuter"),
        ("Hand-derived from asm/us/boss/bo7/nonmatchings/unk_14CE0/"
         "func_us_80194D3C.s against the byte oracle.", "hand-derived"),
        ("Body derived from the target assembly; no donor body was close.",
         "hand-derived"),
        # The giant-bro and prim-helper shims state the method as "Body at
        # <header> ... via the giant-bro shim". Neither phrase was recognised,
        # so fixing the batch-commit over-attribution turned seven records that
        # said how they were made into `unknown`.
        ("Body at src/st/giantbro_helpers.h:35 (static func_801CD78C) via the "
         "giant-bro shim (#67). No stub remains.", "shim-header"),
        ("Body at src/st/prim_helpers.h:4, a shared implementation; "
         "rno0/e_armor_lord_guardian.c calls it.", "shim-header"),
        # The BO6 RIC twins state the donor as "adapting ... from <file>.c".
        ("Matched by adapting the reduced BO6 state machine from "
         "src/ric/pl_steps.c:RicStepCrouch.", "twin-port"),
        ("Matched from src/ric/pl_subweapon_cross.c:"
         "RicEntitySubwpnCrashCross with BO6 differences preserved.",
         "twin-port"),
        ("Matched by adapting src/ric/pl_subweapon_holywater.c:"
         "RicEntitySubwpnHolyWaterBreakGlass to the BO6 overlay.",
         "twin-port"),
        # StepTowards and PrimDecreaseBrightness name a header as the body's
        # home without saying "verbatim copy" or "Body at".
        ("Removed `static` from header body; body otherwise verbatim.",
         "shim-header"),
        ("prim_helpers.h has two bodies (Primitive* and Primitive2*). "
         "Confirmed the correct variant against the target .s.", "shim-header"),
    ]
    for note, want in cases:
        got = attribute({"notes": note, "function": "f"})["primary"]
        ck(got == want, f"{want:14} <- {note[:52]}", f"got {got}")

    print("\nprecedence reflects which step was DECISIVE")
    r = attribute({"notes": "Matched via permuter seed promotion 735->160->0; "
                            "the model's C was the starting point",
                   "function": "f"})
    ck(r["primary"] == "permuter",
       "a model draft finished by the permuter counts as permuter")
    ck("claude-manual" in r["contributors"] or "permuter" in r["contributors"],
       "but the other contributor is still recorded, not discarded")
    r2 = attribute({"notes": "Shimmed via src/st/collision.h", "function": "f",
                    "claimed_by": "fleet-oc-1"})
    ck(r2["primary"] == "shim-segment",
       "a shimmed function is NOT credited to the worker that held the record")

    print("\nstructural evidence works without any prose")
    r3 = attribute({"notes": "", "iterations": 4210, "function": "f"})
    ck(r3["primary"] == "permuter",
       "a positive iteration count is set only by the permuter loop")
    ck("iterations=4210" in " ".join(r3["evidence"]),
       "and the evidence says so, so the call can be checked")

    print("\nnegated permuter prose is not permuter evidence")
    r8 = attribute({"notes": "Hand-derived from the retail assembly. "
                             "The permuter was retired with no improvement.",
                    "iterations": 4, "function": "f"})
    ck(r8["primary"] == "hand-derived",
       "a note that says the permuter did not close it stays hand-derived")
    ck("permuter" not in r8["contributors"],
       "and the retired search is not listed as a contributor")
    r9 = attribute({"notes": "Permuter retired at score 40; the body was then "
                             "written by hand from the assembly.",
                    "function": "f"})
    ck("permuter" not in r9["contributors"],
       "a retired permuter does not count even without an explicit METHOD")

    print("\nexplicit METHOD= tokens outrank inferred structure")
    r10 = attribute({"notes": "METHOD=HAND-DERIVED. Derived from the retail "
                              "assembly; a permuter seed was tried first.",
                     "iterations": 4, "function": "f"})
    ck(r10["primary"] == "hand-derived",
       "a declared method beats an iteration count left by an earlier seed")
    ck("permuter" not in r10["contributors"],
       "and the earlier seed is history, not a contributor to the match")

    print("\nbatch commit subjects speak only for the functions they name")
    subj = ("BO7: adopt Breakable and Debris conversions; func_us_80195C50 body "
            "stays one instruction off until the permuter closes it")
    ck(classify_commit(subj, "EntityBreakable") == set(),
       "a permuter clause about another function does not reach this one")
    ck("permuter" in classify_commit(subj, "func_us_80195C50"),
       "but the function the clause names still gets the evidence")
    r11 = attribute({"notes": "", "function": "EntityBreakable"},
                    subj, "someone")
    ck("permuter" not in r11["contributors"],
       "and the false contributor does not survive into the verdict")
    # The commit table mapped `harvest` to shim-header and `shim` to
    # shim-segment. Both are the wrong family: a harvest commit is an upstream
    # harvest, and a shim commit that names a header is a header shim.
    ck("upstream-harvest" in classify_commit(
        "bo6: harvest func_us_801B9144 from upstream us_39144.c",
        "func_us_801B9144"),
       "a harvest commit is upstream-harvest, not a header shim")
    ck("shim-header" in classify_commit(
        "ST/RNO0: shim giantbro_helpers_2, func_801CD91C matched",
        "func_801CD91C"),
       "a shim commit names the header shim, not the segment work")

    print("\nproofs are read when the note has no method")
    proof = ("build/us/BO6.BIN sha1=fe067af9b7adca08dc99b108129a0f45a7ad45cd "
             "verified against config/check.us.sha")
    # Real RNO0 proof text. The note is empty, so the proof is the only place
    # the record states how the body arrived.
    rno0 = ("verify_build us -> 77/77 OK after copying verbatim body from "
            "src/st/create_entity.h into src/st/rno0/create_entity.c "
            "[scheduler-verified: 77/77 artifacts byte-exact]")
    r12 = attribute({"notes": "", "proof": rno0,
                     "function": "CreateEntityFromLayout"})
    ck(r12["primary"] == "shim-header",
       "a proof that names the shared header attributes the record")
    ck("proof:" in " ".join(r12["evidence"]),
       "and the evidence says the proof decided, not the note")
    r13 = attribute({"notes": "Matched via permuter seed promotion 735->160->0.",
                     "proof": rno0, "function": "f"})
    ck(r13["primary"] == "permuter",
       "a note that states a method is never overruled by the proof")
    ck("shim-header" not in r13["contributors"],
       "and the stale proof is not counted as a contributor")
    r14 = attribute({"notes": "", "proof": "METHOD=TWIN-PORT from "
                                            "src/ric/pl_steps.c.",
                     "function": "f"})
    ck(r14["primary"] == "twin-port",
       "an explicit METHOD= token in the proof is still a declaration")
    r15 = attribute({"notes": "", "proof": "Hand-derived from the assembly.",
                     "iterations": 4, "function": "f"})
    ck(r15["primary"] == "hand-derived" and "permuter" not in r15["contributors"],
       "a hand-method proof suppresses a leftover iteration count")
    r16 = attribute({"notes": "", "proof": proof, "function": "f"})
    ck(r16["primary"] == "unknown",
       "a proof that is only a build receipt is not evidence")

    print("\noverwritten notes are detected, not silently counted as blank")
    ck(note_is_proof_only(proof),
       "a build receipt is recognised as carrying no method information")
    ck(not note_is_proof_only("Verbatim copy from st_common.h:426-430."),
       "a real method note is not mistaken for a receipt")
    r4 = attribute({"notes": proof, "function": "f"})
    ck(r4["primary"] == "unknown",
       "and it yields unknown rather than an invented source")
    ck(r4["note_overwritten"],
       "flagged as overwritten, which is a different gap from never-recorded")

    print("\nthe report never invents an attribution")
    r5 = attribute({"notes": "", "function": "f"})
    ck(r5["primary"] == "unknown" and not r5["contributors"],
       "no evidence at all yields unknown with no contributors")
    ck("unknown" in SOURCES and _PRECEDENCE[-1] == "unknown",
       "unknown is last in precedence, so anything real outranks it")

    print("\nclaimed_by only breaks ties, it never overrides a note")
    r6 = attribute({"notes": "Verbatim copy from st_common.h:1.",
                    "claimed_by": "fleet-oc-2", "function": "f"})
    ck(r6["primary"] == "shim-header",
       "a worker holding the record does not make it a model win")
    r7 = attribute({"notes": proof, "claimed_by": "fleet-oc-2", "function": "f"})
    ck(r7["primary"] == "model-fleet",
       "but with the note destroyed, claimed_by is better than nothing")

    print("\ngit failures degrade the report, they do not break it")
    ck(git_introduced("") == ("", ""), "an empty function name is refused")
    ck(git_introduced("not a real name; rm -rf") == ("", ""),
       "and anything that is not an identifier never reaches git")
    # THE CHECK THAT WAS MISSING. Both cases above return before the
    # subprocess call, so the argv was never actually executed and a literal
    # NUL byte in the format string shipped. Every dashboard button that ran
    # without --no-git died with "ValueError: embedded null byte".
    got = git_introduced("InitializeEntity")
    ck(isinstance(got, tuple) and len(got) == 2,
       f"a REAL identifier reaches git and comes back cleanly ({got!r})")
    ck(all(isinstance(x, str) for x in got),
       "both halves are strings whether or not git found anything")
    ck(all("\x00" not in x for x in got),
       "and no NUL survives into the result")
    # Scope to CODE lines. The first version of this scanned the raw source
    # and matched the comment above explaining the bug, which is the same
    # class of mistake as the assertions that matched their own prose earlier
    # today: a check that reads documentation instead of behaviour.
    body = inspect.getsource(git_introduced)
    code = "\n".join(l for l in body.splitlines()
                     if not l.lstrip().startswith("#"))
    code = re.sub(r'""".*?"""', "", code, flags=re.S)
    ck("\\x00" not in code and "\x00" not in code,
       "the git argv contains no literal NUL; execve cannot carry one")

    print("\nthe full pipeline runs end to end, git included")
    # analyse() with use_git=True is the path the dashboard actually calls.
    rows = analyse([{"status": "matched", "function": "InitializeEntity",
                     "id": "x", "overlay": "ST/RNO0",
                     "notes": "Verbatim copy from st_common.h:506-533."}],
                   use_git=True)
    ck(len(rows) == 1 and rows[0]["primary"] == "shim-header",
       f"one matched record in, one attributed row out ({rows})")

    print()
    if fails:
        print(f"{len(fails)} FAILED:")
        for f in fails:
            print("  - " + f)
        return 1
    print("all checks passed")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--detail", action="store_true",
                    help="one line per matched function")
    ap.add_argument("--source", help="show only this source, with evidence")
    ap.add_argument("--unknown", action="store_true",
                    help="show only records that could not be attributed")
    ap.add_argument("--no-git", action="store_true",
                    help="skip the git pickaxe; faster, slightly less evidence")
    ap.add_argument("--jobs", type=int, default=8,
                    help="concurrent git pickaxes (default 8). The git layer\n"
                         "was 22 minutes sequential; it is the only slow part")
    ap.add_argument("--json", help="write the full attribution to this file")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()

    if a.self_test:
        return self_test()

    recs = load_queue()
    if not recs:
        print(f"no queue at {QUEUE}. Set SOTN_QUEUE if it lives elsewhere.",
              file=sys.stderr)
        return 2
    rows = analyse(recs, use_git=not a.no_git, jobs=a.jobs,
                   progress=True)

    if a.json:
        Path(a.json).write_text(json.dumps(rows, indent=2), encoding="utf-8")
        print(f"wrote {len(rows)} record(s) to {a.json}")

    if a.unknown or a.source:
        want = "unknown" if a.unknown else a.source
        sel = [r for r in rows if r["primary"] == want]
        print(f"\n{len(sel)} record(s) with primary source {want}\n")
        for r in sel:
            print(f"  {r['function'][:40]:40} {r['overlay']:14}")
            if r["note"]:
                print(f"      note: {r['note'][:110]}")
            if r["commit"]:
                print(f"      commit: {r['commit'][:100]}")
            if r["note_overwritten"]:
                print("      (method note was overwritten by a build receipt)")
        return 0

    report(rows, detail=a.detail)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
