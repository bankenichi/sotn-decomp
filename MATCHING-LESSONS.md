# Matching lessons (evidence-backed)

## 0. READ ANY UNFAMILIAR SCRIPT BEFORE RUNNING IT

This rule sits first because violating it cost more than every matching mistake in
this document combined.

`make function-finder` sounds like a read-only reporting command. It is not. It
depends on `prepare-reports`, which runs `fix_matchings.py`, which **renames files
on disk**. Running it once relocated 803 data symbols and broke the build (see 8d).

Before invoking ANY repo script, tool or make target for the first time:

1. Read it. Specifically grep for `rename`, `unlink`, `rmtree`, `remove`,
   `shutil.move`, `os.replace`, `> file`, `git checkout`, `git reset`.
2. Read what it DEPENDS on. `make X` may run three other things first. The
   dangerous one is rarely the target you typed.
3. Ask what its blast radius is if it is wrong, and whether that damage is
   recoverable from git.

**The last point is the real exposure here.** `asm/` is gitignored
(`.gitignore:8,13`), and so is `automation/` (via `.git/info/exclude`). Git cannot
restore either. A tool that corrupts `asm/` forces a full re-extract from the disc
image; a tool that corrupts `automation/` destroys the harness outright. Do not
assume a bad run is undoable just because the repo is under version control.

Preconditions for running something unvetted:
- commit or stash everything first, so `git status` is clean and the diff
  afterwards is unambiguous
- know which directories it can write to
- prefer a read-only mode or a dry-run flag if one exists
- if it touches generated directories, confirm the regeneration path actually
  works BEFORE you need it. `make extract` does NOT restore files that were moved
  out of `nonmatchings/`, which we discovered only while trying to recover.


Heuristics that have actually produced verified byte-exact matches in this repo, with
the evidence that established each one. Every claim here was confirmed by
`verify_build us` returning every hash OK, not by reasoning alone. That was 77/77
when these were written and is 81/81 since the upstream merge added RCHI and RDAI.

Read this before writing C for any INCLUDE_ASM stub. Tier 0 through 3 agents should be
primed with sections 1 to 3, because those three checks accounted for every match
obtained on 2026-07-19.

---

## 1. Check for an existing shared body BEFORE writing any code

`src/st/st_common.h` contains real C implementations of common entity helpers.
Roughly 31 overlay `st_common.c` files consume them with a two-line file:

```c
#include "no0.h"
#include "../st_common.h"
```

Some overlays do NOT do this and instead carry INCLUDE_ASM stubs for functions whose
bodies already exist in that header. For those, the fix is to copy the existing body
verbatim. No new code is written and no reasoning about assembly is required.

**Evidence.** `src/st/rno0/st_common.c` includes only `rno0.h`, never `../st_common.h`.
Five of its stubs had bodies sitting in the shared header. Copying them verbatim matched
all five in a single build, first try:

| Function | Shared body | Result |
|---|---|---|
| `GetDistanceToPlayerX` | `st_common.h:111` | matched |
| `GetDistanceToPlayerY` | `st_common.h:122` | matched |
| `GetSideToPlayer` | `st_common.h:138` | matched |
| `GetSineScaled` | `st_common.h:360` | matched |
| `GetAngleBetweenEntities` | `st_common.h:420` | matched |

### 1a. The technique only works for functions with NO static support data

This is the single best predictor, established 2026-07-20 across 4 files and 12
failures. Relocating a shared-header body works when the function needs only code.
It fails when the function references **static support data** (lookup tables, anim
frames, hitbox arrays, init structs), because RNO0 has that data only as unnamed
raw-address globals like `D_us_801D4B4C`. Relocating the body then forces you to
define new named data, which creates duplicate rodata/BSS that does not land at the
original addresses. It compiles cleanly and produces wrong bytes every time.

**Cheap pre-check, do this BEFORE attempting anything.** Look at the function's
`.s` stub under `asm/us/.../nonmatchings/`:

- zero `D_us_` references -> likely a free match, attempt it
- ~~any `D_us_` references -> it will compile and fail. Skip it.~~

**SUPERSEDED 2026-08-02. Do not skip on this signal alone.** The whole shim
campaign of that day contradicts it: `e_red_door`, `st_update`, `collision`,
`e_particles`, `e_medusa_head` and `e_lock_camera` all reference `D_us_`
support data and all MATCHED. Eleven functions.

What changed is that a `D_us_` reference is now a solvable placement problem
rather than a wall:

- give the stem its own `.data, <stem>` (and `.bss, <stem>` where the header
  declares uninitialised storage) splat segment, so the compiled C owns those
  bytes instead of duplicating them;
- NAME the symbol in `config/symbols.us.<overlay>.txt` or in the owning `.c`,
  so siblings referencing the same storage still link. `g_ItemIconSlots` (was
  `D_us_801D4B4C`) and `g_EInitDamageNum` (was `D_us_80180ABC`) are worked
  examples.

The revised rule: a `D_us_` reference means **do the placement work first**, not
**give up**. What genuinely blocks a shim is the stage's code or data being a
different SIZE from what the header emits; see `docs/shared-header-
parameterisation.md`.

Evidence:

| Function | file | `D_us_` refs | Result |
|---|---|---|---|
| AnimateEntity | st_common.c | none | matched |
| BottomCornerText | popup.c | none | matched |
| the 19 st_common.c harvest | st_common.c | none | 19/19 matched |
| Update | st_update.c | `g_ItemIconSlots` | compiled, wrong bytes |
| HitDetection | collision.c | 9 lookup tables | compiled, wrong bytes |
| EntityThornweed | e_thornweed_corpseweed.c | sensors, anim, hitbox | compiled, wrong bytes |
| EntityClockHands + 2 | e_clock_room.c | positions, anim, shadow | compiled, wrong bytes |

**Probe one function per file before batching.** Viability is per-file, because
whether the overlay carries named symbols varies by file. If the probe fails,
abandon the whole file rather than grinding; every "then" function in that file
will fail for the same reason.

**Important caveat.** Do not blanket-add `#include "../st_common.h"` to such a file.
`rno0/st_common.c` already defines its own `MoveEntity`, `FallEntity`, `GetSine`,
`Ratan2Shifted`, `Ratan2`, `SetStep`, `SetSubStep` and `EntityDummy`, so a blanket
include causes redefinition errors. Replace stubs individually.

**Second caveat: divergent variants exist.** RNO0's own `GetSine` and `Ratan2` have
different signatures and bodies from the shared header versions:

```c
// rno0/st_common.c:44           st_common.h:365
s16 GetSine(s32 arg0) {          s16 GetSine(u8 arg0) {
    return g_SineTable[arg0 & 0xFF];  return g_SineTable[arg0]; }
```

So a shared body is a strong candidate, not a guarantee. Always confirm with a build.

---

## 2. Infer parameter width from the absence of masking

If the target assembly stores an argument with **no preceding `andi $aN, 0xff` or
`andi $aN, 0xffff`**, the parameter is full width (`s32`), not `u8` or `u16`.

Declaring a narrow parameter makes the compiler emit a truncation instruction the
original does not contain, so the function compiles cleanly and produces wrong bytes.

**Evidence.** `BO6_RicSetStep` in `src/boss/bo6/us_39144.c`. Target asm is three
instructions with no mask:

```
lui $at, %hi(RIC_step)
sh  $a0, %lo(RIC_step)($at)
lui $at, %hi(D_80076306)
sh  $zero, %lo(D_80076306)($at)
jr  $ra
```

With `void BO6_RicSetStep(u8 step)` the build produced `BO6.BIN: FAILED`.
The only change to `s32` matched it:

```c
extern u16 RIC_step;
extern u16 D_80076306;

void BO6_RicSetStep(s32 step) {   // s32, NOT u8
    RIC_step = step;
    D_80076306 = 0;
}
```

Update the forward declaration too (`us_39144.c:111`), or the signatures conflict.

---

## 3. Mirror neighbouring matched functions

Style in this repo is load-bearing for byte-exactness, not cosmetic. Before writing,
read the already-matched functions in the same file and copy their conventions: how they
type their locals, whether they declare globals `extern` inline above the body or reach
through a struct pointer, and how they structure early returns.

**Evidence.** The `s32` parameter for `BO6_RicSetStep` was corroborated by its matched
neighbour `func_us_801B9ACC` in the same file, which also takes `s32 arg0` and declares
its target global `extern` immediately above a short body.

---

## 4. Declaration placement can break a build; function order changes layout

Declarations emit no code, so they may be moved freely. Function definitions may NOT be
reordered, because their order determines the binary layout.

**Evidence.** `GetSineScaled` sat at `rno0/st_common.c:40` but
`extern s16 g_SineTable[];` was declared at line 42. Replacing the stub in place would
have referenced the symbol before its declaration. The fix was to move the **extern**
above the function and leave the function where it was. Moving the function instead
would have changed the layout of RNO0.BIN.

---

## 5. Unnamed union offsets are a defer signal, not a guess target

Entity code frequently indexes `g_CurrentEntity` as an array with stride `0xBC`
(`sizeof(Entity)`, `include/game.h:944`) and writes into the `Ext ext` union
(`include/entity.h:4484`, spanning 0x7C to 0xB8).

When the assembly touches an offset with no clearly named member in that roughly
80-member union, an agent guessing a member name produces code that fails to **compile**,
which is a different and less useful failure than wrong bytes.

**Evidence.** `func_us_801CFE6C` stores `sb $zero` at Ext-relative offset 0x2E, which no
documented member covers. It was the single `BUILD FAILED` among 15 escalations while the
other 14 compiled. Correctly deferred rather than guessed.

Either identify the true member from `include/entity.h`, or use an explicit byte cast:

```c
*((u8*)&g_CurrentEntity[i].ext + 0x2E) = 0;
```

---

## 6. Failure taxonomy: "compiles but wrong bytes" is not "failed"

The queue's `escalated` status flattens four materially different outcomes. Distinguish
them by the `notes` field, because each routes somewhere different:

| Notes contain | Meaning | Route to |
|---|---|---|
| `built, but ... does not match` | compiled, wrong bytes | next model tier, then permuter |
| `BUILD FAILED` | did not compile | usually a scope or union-naming problem |
| `worker error:` | harness defect, never got a fair attempt | fix the harness, then requeue |
| `INCLUDE_ASM stub not found` | stale seed entry | verify against tree before requeueing |

On 2026-07-19, 14 of 15 escalations were the first kind. Treating them as outright
failures understated how close they were.

---

## 7. Verify the baseline before testing anything

A dirty tree invalidates every conclusion. Matched functions legitimately remain applied,
so `git status` showing modified files is normal and does **not** by itself mean the tree
is broken. Confirm with the oracle instead:

```
make_build VERSION=us   then   verify_build us   ->  expect every artifact OK
```

A worker killed mid-run cannot execute its own `restore()`, so orphaned edits are
possible in principle. On 2026-07-19 the baseline was verified clean at 77/77 after a
hard fleet kill, so `restore()` held, but the check is cheap and must not be skipped.

---

## 7b. verify_build hashes DISK, so always build immediately before verifying

`verify_build` recomputes hashes of the artifacts currently on disk. It does not
build. If a source edit has not been compiled and linked, or a worker was killed
mid-flight, it reports on a stale tree and can show a FAILED artifact that is not
actually broken.

Observed 2026-07-20: an agent finished a batch at a genuine 77/77, the fleet
worker was then killed mid-build, and the next bare `verify_build` reported
`RNO0.BIN: FAILED`. A plain `make_build` recompiled two stragglers
(`create_entity.c`, `no2/stage_data.c`) and it returned to 77/77 with no source
change at all.

Always `make_build` then `verify_build`, as one pair. Never trust a bare
`verify_build` after any interruption, and never revert a function on the strength
of one without rebuilding first.

## 8. Annotation is part of the deliverable, and it is free

A byte-exact decompilation nobody can read has little value. `CONTRIBUTING.md:11`
says the same thing from the project's side: placeholder names prefixed `func_`,
`D_` or `Unk` are meant to be identified and renamed, and readability is deferred
work, not optional work.

**Comments and local variable names cannot change the generated machine code.**
They are free. There is never a matching-related reason to omit them.

Required of every generated function:
- a short comment above it saying what it does in terms of game behaviour (which
  entity, which state, what effect), not a restatement of the C
- locals named for meaning (`angle`, `distance`, `prim`, `timer`), never m2c
  artefacts like `arg0`, `var_a0`, `temp_v1`, `phi_a1`
- a comment on any line whose reason is not obvious: a magic constant, a shift
  used as a divide, a fixed-point scale, a deliberate signed/unsigned choice, or
  a field reached by raw offset
- honest uncertainty. "unclear, possibly a cooldown" is useful; a confident wrong
  explanation is worse than none

Prefer named struct fields over raw offsets where the field exists. Compare two
real proposals for `UnkPolyFunc0`, both byte-exact:

```c
*(u8*)((char*)prim + 0x2B) = 0;       // opaque
prim->p3 = 0;                          // same bytes, actually readable
```

### Two harness bugs that were suppressing this (fixed 2026-07-20)

1. The system prompt said "output ONLY C code, no markdown fences, **no
   commentary**". That was meant to stop the model wrapping output in prose, but
   it reads as "do not write comments", and the model complied. Now states that
   "no prose" refers to text outside the C and explicitly requires comments.

2. `clean_code()` deleted every function-level doc comment anyway. `_C_START` put
   `#`, `//` and `/*` inside an alternation ending in `\b`, and there is no word
   boundary between `/` and a following space, so comment lines never matched and
   were treated as leading prose. This also silently dropped any `#include` the
   model emitted. Fixed by moving the non-word tokens to their own branch with no
   `\b`.

Both bugs were invisible in the output: the code matched, so nothing failed. The
only symptom was that 33 matched functions carry zero explanatory comments.

### Outstanding debt

Everything matched before 2026-07-20 is unannotated, and 64 machine-generated
identifiers remain across `src/st/rno0/` and `src/boss/bo6/`. Backfilling is ideal
haiku work: it is mechanical, and since comments and local names cannot affect
codegen, a full `verify_build` after each file should still return fully green. If it
ever does not, something other than a comment was changed.

## 8b. Running the decomp-permuter (first working procedure, 2026-07-20)

The permuter was installed but had never been run. It needed two fixes before it
worked at all. Both are committed; you should not have to repeat them.

**Setup fixes that were required:**

1. `import.py` searched only `permuter_settings.toml`, `tools/permuter_settings.toml`
   and `config/permuter_settings.toml`, but this project's real settings live at
   `tools/sotn_permuter/permuter_settings.us.toml`, which it never checks. Without
   a settings file it falls back to Makefile dry-run discovery and fails with
   "Failed to find compile command", because this build is ninja-driven.
   Fix: `config/permuter_settings.toml` now exists as a copy, so auto-discovery
   finds `compiler_command` / `assembler_command` directly.
2. `tools/decomp-permuter/src/objdump.py` looked for `mips-linux-gnu-objdump`;
   this toolchain only has `mipsel-linux-gnu-objdump`. It also used
   `-m mips:4300` where the PSX target is r3000.
   Fix: added the mipsel executable to MIPS_SETTINGS and changed the arch to
   `-m mips:3000`. This mirrors what `permuter_loader.py` already patches in
   process, which the connector's CLI path bypasses.

**Procedure:**

1. The permuter needs a COMPILING, NON-MATCHING function as its seed. Our `near`
   records were reverted to `INCLUDE_ASM` stubs, so you must first re-apply
   compiling C to the stub and build to confirm it compiles.
2. `permuter_import c_file=<the .c file> asm_file=<asm/us/.../NAME.s>`
   Creates a work dir at `nonmatchings/<NAME>/` in the repo root, containing
   `base.c`, `target.o`, `target.s`, `compile.sh`, `settings.toml`.
3. `permuter work_dir=nonmatchings/<NAME>`
4. Results appear as `output-<score>-<n>/` directories, each with `score.txt`,
   `diff.txt` and `source.c`. Score 0 means the isolated function object agrees.
   It is worth a build, not yet a match. Anything above 0 is a near miss; lower
   is closer after relocation aliases have been normalized.
5. Always revert the seed C to the stub afterwards unless you got a real match,
   then `make_build` + `verify_build` to confirm every expected artifact.

**Operational rule:** run searches with `job_start(action="permuter", ...)` and
poll `job_status`. Debug mode is bounded and may run synchronously. Do not
relaunch on top of a live search.

**Do NOT point the permuter at a static-data failure.** It searches for equivalent
code generation. It cannot change where rodata or BSS lands, so any function
failing per section 1a (duplicate data at the wrong address) is out of scope. Of
13 `near` records, only about 5 were genuine permuter candidates; the other 8 were
1a failures.

### 8c. Historical first campaign: reason about types before searching

Honest scoreboard after the first campaign: **5 permuter runs, 0 matches.** Best
scores were 340 on `BO6_ReboundStoneBounce2` and 220 on two others. Meanwhile 4 of
the 5 targets were resolved by other means in the same session.

What actually solved them:

- `func_us_801AD2F0`: the asm had an `sll`/`sra 16` pair. That sign-extension is
  only emitted for a parameter NARROWER than a register, so the params had to be
  `s16`, not `s32`. Changing the types matched it outright. The permuter had been
  stuck at 220 with the wrong types, and no amount of searching would have fixed
  a type error.
- `func_us_801B77D8`: the target branches `bgtz` to the store-1 block with store-0
  as fallthrough. That layout only reproduces if the condition is written
  INVERTED, `if (diff <= 0) {0} else {1}`. A natural if/else and a ternary both
  failed. Branch *form*, not just branch semantics, is load-bearing.
- `func_801D0B40` and `func_801CE228`: already implemented and already matching.
  The queue held stale `near` records for them.

The lesson: a permuter score that plateaus (220, 340) usually means the seed is
wrong in a way the search cannot reach, typically a parameter type, a signedness,
or a branch form. Treat a plateau as a signal to go back and re-read the asm, not
as a reason to search longer. Use the permuter only after types, widths and branch
shape are confirmed correct and the remaining difference really is scheduling.

Also: verify a `near` record still reproduces before spending effort on it. Two of
these four needed no work at all.

### 8c-1. Relocation spelling is not codegen, and scheduling needs its own class

The BO6 CrashBibleBeam seed exposed two different phenomena that the old score
collapsed. The target used `g_api_PlaySfx` while C emitted `g_api+0x68`, and an
interior data label while C emitted `array+2`. They resolve to the same addresses
and produce the same linked bytes. Scoring their object-file spelling added six
false register differences and hid the real result.

New imports record the overlay link map. The vendored scorer resolves symbols
and addends to address identities, with MIPS `%hi/%lo` semantics, before it
compares operands. The same seed then reported zero register differences and one
reordering, score 60. Do not make source uglier to imitate a relocation alias.

The remaining reordering was legal output from the exact PSYQ 4.0 compiler and
the project's real flags. It came from source alias and API call surface, not a
wrong compiler executable. Treat this as a bounded search problem: compare
`g_api.Member`, `g_api_Member`, cached function pointers and temporary placement,
then use the permuter. `asm_delta.py` now calls this `schedule-only` when the
instruction-shape multiset is identical.

### 8c-2. Reconcile disjoint best outputs before declaring a plateau

`func_us_801B001C` stalled at score 90 for 39,751 iterations, but the stopped
workdir held four score-70 outputs. Each changed a different collision path from
an explicit `velocityY` temporary to a direct field update, and each removed 20
points independently. Applying all four preserved diffs to the same seed reached
score 10. A separate score-80 output assigned the byte parameter through a
temporary inside the compound addition; adding that disjoint finding reached
score 0 and the controlled full build verified 81/81.

The best numeric directory is not always the best complete answer. Before
calling a search stalled, read every lowest-score `diff.txt`, identify changes
whose hunks do not overlap, combine only independently proven improvements, and
rescore their union. Preserve the original outputs as the evidence for every
combined mutation.

One more boundary matters: sequence alignment over a structural near miss may
pair unrelated `jal` instructions. It once proposed `rand -> InitializeEntity`.
Near alignment may provide diagnostics and codegen hints, but only a clean,
position-aligned twin may perform automatic operand substitutions.

First run result: `BO6_ReboundStoneBounce2`, best score 340 across several
outputs, no match. A negative result on a genuinely hard scheduling difference.

## 8d. DO NOT run `make function-finder` unpatched. It breaks the build.

Diagnosed 2026-07-21 after it moved **803 data symbols** and took the build down.

**What happens.** `make function-finder` depends on `prepare-reports`
(`Makefile:296-298`), which runs `tools/function_finder/fix_matchings.py`. That
script, NOT the finder itself, relocates `.s` files from `nonmatchings/` to
`matchings/` (`fix_matchings.py:89-92`):

```python
for path in actually_matches:
    new_path = Path(path.as_posix().replace("nonmatchings", "matchings"))
    new_path.parent.mkdir(parents=True, exist_ok=True)
    path.rename(new_path)
```

**The bug.** The disk sweep takes EVERY `.s` under `nonmatchings/`, data included
(`fix_matchings.py:9-16`). But the "still not matching" set it compares against is
filtered to code only (`fix_matchings.py:28`):

```python
map_file = map_file.filterBySectionType(".text")
```

Rodata symbols like `D_us_801A7028` live in `.rodata`, so they can never appear in
that set. Line 82-84 then computes `actually_matches` as "on disk but not in the
non-matching map", which classifies **every data symbol as matching** and moves it.
The disk scan covers data; the correctness check does not.

**Why that breaks the build.** `INCLUDE_RODATA(FOLDER, NAME)` expands to a literal
hardcoded path (`include/include_asm.h:46-49`). There is no search across
`nonmatchings/` and `matchings/`. `fix_matchings.py` renames the file and never
touches the `.c`, so the source still points at the old path and the assembler
fails with "can't open ... nonmatchings/.../D_us_801A7028.s".

**`make extract` will NOT repair it.** `asm/` is gitignored (`.gitignore:8,13`),
and splat only ever populates `nonmatchings/`. Once a file has been relocated into
`matchings/` it is orphaned from both the source path and the extractor output.
Recovery is a manual move back, which is what we did for all 803.

**Its legitimate purpose** is narrow, per its own header comment
(`fix_matchings.py:3-4`): cases where splat wrongly assumes a FUNCTION does not
match, e.g. code `#ifdef`-ed out for a version. It was never meant for data.

**Rule:** never run `make function-finder` or `fix_matchings.py` on this repo
unpatched. To get the report without the mover, run
`tools/function_finder/function_finder_psx.py` directly; it only reads
(`function_finder_psx.py:44` requires `"nonmatchings" in str(path)`) and moves
nothing.

## 9. Renaming placeholder symbols (func_XXXXXX, D_XXXXXXXX, Unk*)

Comments and local names are free. Symbol renames are NOT. A placeholder name
appears in at least four places that must change together:

- the source `.c`, plus any forward declaration or header
- `config/symbols.us.strno0.txt` (name = address)
- `config/symbols.pspeu.strno0.txt`, the other version's table
- `asm/us/st/rno0/nonmatchings/<file>/<symbol>.s`, whose path encodes the symbol

So it is a scripted, atomic, multi-file operation followed by a full
`verify_build`, not a hand edit. Do it in its own pass, never mixed into a
matching or annotation change.

**Rename only from evidence, never from a guess.** In priority order:

1. **A sibling overlay already named it.** Around 26 overlays share
   implementations. If RNO0 has `func_801CF778` and NO0 or NP3 has the same
   function under a real name, take that name. Zero inference, highest
   confidence. This is how `func_801CF778` was identified: an already-matched
   sibling with the same opcode sequence exists under `asm/us/st/np3/`.
2. **Call sites.** What calls it, from which state, usually fixes the role.
3. **Observed behaviour.** Weakest; keep the placeholder unless it is clear.

**Let the annotation pass select the candidates.** Annotate first, since that is
safe and free. A function whose comment states a confident purpose is a rename
candidate. A function whose comment hedges, "unclear, possibly a cooldown", is
NOT. The hedge is the signal, and renaming on a hedge bakes a guess into a symbol
name where it looks authoritative forever.

**Follow the project's existing conventions** rather than inventing a scheme:
`EntityDiplocephalusTorso`, `BO6_RicSetStep`, `GetAngleBetweenEntities`. Note this
is a fork of an upstream project, so gratuitous renames create merge conflicts;
prefer names upstream would plausibly choose, and consider contributing them back.

Be especially conservative with `D_` globals: they can be referenced from several
overlays, so the blast radius is wider than a static function's.

## 10. Build serialization is mandatory

`worker_direct.py` serializes apply, build and verify behind `BuildLock`. The MCP
connector's `make_build` does **not** take that lock.

Therefore parallel agents must never build. Two agents editing different `.c` files and
building the same tree will interleave, and each will read the other's failure as its own.

The working pattern is: parallelize analysis, serialize the build.

## 10b. A generation failure must cost one attempt, never the function

Until 2026-07-21 the generation call in the attempt loop was unguarded. Any
exception escaped to the per-function handler, which abandoned the function and
discarded every remaining attempt.

It hid for weeks because the http backend never triggered it: streaming plus the
degeneration detector always cut in before a hard timeout. The cli backend has
neither, so the timeout IS its normal failure mode. First cli run: attempt 1/4 on
`BO6_CheckHighJumpInput` hit the 191s attempt budget, and the worker moved
straight to another function, throwing away three unused attempts.

Two lessons, and the second is the general one:

- Retries are the ONLY consumer of asm-differ feedback. Attempt 1 has no diff to
  learn from by definition, so silently losing attempts 2-4 does not cost 75% of
  the effort, it costs 100% of the *informed* effort.
- **A backend swap changes which failure modes are reachable, not just speed.**
  Guards that were never exercised on one backend become the hot path on
  another. When adding a backend, ask which existing safety nets depended on
  properties (streaming, incremental output, local latency) that the new one
  does not have.

Related: budgets must be backend-aware. `FUNC_BUDGET` now defaults to 1800s for
cli and 900s for http, because measured OpenCode attempts run 120-190s against a
191s slice. Raise the budget rather than cutting `MAX_ATTEMPTS`; trading away
retries makes every attempt a blind first attempt.

## 10c. Identical wrong output from two models means look upstream of the model

On 2026-07-21, `func_us_801B9DE4` was generated by local llama and by
OpenCode `big-pickle` seven hours apart. The two outputs were logically
identical, including the odd part: a store of 8 to `timers[1]` immediately
overwritten by 0xC.

Two unrelated models converging that precisely is not a coincidence, and it is
worth stopping to investigate rather than escalating to a bigger model.

The investigation, all read-only and costing nothing:

- Hypothesis: `timers[]` aliases distinct struct fields, so no C could
  reproduce the stores. **Falsified.** `include/game.h:1959` puts
  `s16 timers[16]` at `0x330`, so `timers[1]` is `0x332` and `timers[8]` is
  `0x340`, matching the assembly exactly. `unk44` is `0x394`, also correct.
- The redundant store is genuinely present in the original assembly
  (`asm/us/boss/bo6/nonmatchings/us_39144/func_us_801B9DE4.s`): `0x332 = 8`,
  then `0x340 = 0xC`, then `0x332 = 0xC`.

So the models understood the function correctly, mapped every offset correctly,
and still did not match. The remaining difference is codegen shape, not
comprehension.

**Consequence for routing:** a bigger model cannot fix semantically correct C.
This is permuter work. See 10d.

Corollary worth remembering: when two independent systems produce the same wrong
answer, the fault is almost always in what they were both given, not in either
of them. Check the shared input before replacing either consumer.

## 10d. Route by failure KIND: "compiled but wrong bytes" is a `near`, not an `escalated`

`scheduler.py:303` has always said it plainly: report *"'near' if it compiles but
does not match"*. The worker did not. Until 2026-07-21 it reported EVERY
exhausted function as `escalated` with `score 0`, whether the C compiled and
missed by a few instructions or never built at all.

Why that matters, and it is not cosmetic:

- The tier table routes `near` records to the **permuter, first, because it costs
  no tokens**. Codegen near-misses are precisely what the permuter solves.
- `escalated` routes to the paid model tiers.

So the harness was sending its free-to-solve records to the expensive tier, and
starving the free tool of the only inputs it can use. Every `escalated` count
reported before this date is inflated and should not be read as "needs a
stronger model".

The fix tracks whether any attempt compiled (`compiled_once`) and picks the
status from that. Note the asymmetry: ONE attempt compiling is enough to make it
`near`, because that proves the function is reachable in C.

Preserve the body before restoring the source. Write the exact applied C to
`automation/candidates/`, report the record as `near` with the seed path and
build evidence, then snapshot the queue. On 2026-08-18 the Luna shadow run
compiled `BO6_RicStepStand` at 80/81 and localized it to `-0x4`, but the root
restored the stub before saving the body. The exact patch was recoverable from
the Codex task transcript and was saved later. That recovery was luck. A green
restored tree does not excuse losing the only compiling form.

An exact body is not yet a usable permuter seed. The body may have compiled only
because its original file supplied a local header or an earlier flat extern.
Keep the captured body unchanged, add the same standalone context around it,
then require both a clean `permuter_import` and a successful debug compile.
Retracted 2026-08-18: `permuter_import` no longer reports a parse error and then
returns success. It first retries after replacing unrelated function bodies with
declarations, which lets an ordinary target coexist with GNU computed goto code
elsewhere in the file. If the selected function itself cannot parse, import exits
nonzero and creates no work directory. A debug compile remains the validation
gate because parsing alone does not prove codegen.

General form: when a pipeline records outcomes, a single "failed" bucket
collapses distinctions the downstream router needs. If two failures have
different owners, they need different statuses.

## 10e. Whole-tree verification must happen inside the build lock

`scheduler.py` refuses `matched` unless it can re-verify, and it re-verifies the
WHOLE tree: all 81 hashes, not just the overlay in question. That check is right
and worth keeping. It is what stops a worker claiming a match while the tree is
broken.

But the worker reported the match AFTER releasing `BuildLock`. In that window
another worker applied its own edit, and the scheduler saw
`76/77 OK, 1 MISMATCHED` for an overlay the reporting function never touched. A
real, verified match was rejected and filed as `escalated`.

The defect is structural and provable by reading the code: the report was
outside the lock, and the scheduler's check is global. It does not depend on any
particular record to be real.

**What is NOT established: that it has actually cost a match yet.** The retriage
first flagged `func_us_801B9D74` and `func_us_801B20F4` as confirmed casualties,
on the strength of a scheduler rejection naming an overlay those functions never
touched. That was wrong, and checking took ten minutes:

- `func_us_801B9D74`'s archived C references `g_Ric.unk394`, a field that exists
  nowhere in the tree. It also omits two stores the asm makes (`0x28` to
  `g_Ric + 0x346`, and `RIC_velocityY = 0`). It cannot have compiled.
- `best_score` 100 was not evidence either. `scheduler.py` `sys.exit`s on a
  rejected `matched` BEFORE `q = Queue()`, so that path never writes a score.

Both were then requeued as ordinary `near` records.

The meta-lesson, which is the expensive one: **a plausible mechanism plus a
suggestive error message is not a confirmed instance.** The race was genuine, so
the story felt complete, and that is exactly when the evidence stops being
checked. Confirm the instance separately from the mechanism, and label them
differently until you have.

The rule: **if a check is global, every mutation it can observe must be
serialised with it.** A lock that covers apply and build but not the verification
that consumes them is not a lock, it is a race with extra steps. Section 10 said
parallel agents must never build; this is the same hazard one level up, where the
verifier is the thing being raced.

Symptom to recognise: a rejection naming an artifact your change does not touch.
That is never a real failure of your function. Treat it as evidence of a
concurrency defect, not of a hard function.

## 10f. Give the model the declarations, or it will guess a type and miss

`build_prompt` used to send exactly two things: the assembly and the m2c draft.
Nothing told the model which symbols existed, what type they were, or that it
had to declare them. So it guessed. A guess can be semantically right and still
generate different code.

Measured, 2026-07-21. `func_us_801B9DE4` and `BO6_RicSetSlide` sat as
near-misses for hours and were used as evidence that the local model had
plateaued. Both matched on the first try after one change:

```c
extern AnimationFrame D_us_80182010[];   /* was absent entirely */
BO6_RicSetAnimation(D_us_80182010);      /* model wrote &D_us_80182010 */
```

For `extern T NAME[]`, passing `NAME` and passing `&NAME` compile to different
code. The declaration was already present in the SAME source file. The harness
never showed it.

**The fix is to harvest, never to synthesise.** `lookup_declarations()` greps
`src/` and `include/` for how the tree already declares each symbol the asm
references, and puts those lines in the prompt verbatim. If the repo does not
declare a symbol, the prompt says nothing about it. A synthesised
`extern s32 D_us_X;` for something the repo declares as
`extern AnimationFrame D_us_X[];` would manufacture the exact bug this prevents.

Refinement, 2026-08-22: "the repo does not declare it" was too narrow because
the retained assembly is also repository evidence. A raw `D_*` label in an
overlay's data, rodata or bss assembly carries an exact owner, storage directive
and byte span; the target load opcode supplies signedness and access width.
Those facts support an address-based prompt declaration without inventing a
semantic type. Global addresses inside `g_Entities` can likewise be resolved
from configured array anchors, the 0xBC Entity stride and annotated member
offsets. `data_declarations.py` centralizes both paths for the worker and
coverage ranker, and refuses absent or conflicting evidence.

The wider lesson, and the reason this went unnoticed for so long: **two failing
consumers with a shared input means the input is the suspect** (see 10c). Both
models produced identical wrong code, which read as "the models agree, so the
function must be hard". It actually read "both were handed the same incomplete
context". A capability ceiling and a context defect look the same from the
outside; the difference is whether you checked what the model was given.

Corollary for triage: before escalating anything to a more expensive tier, ask
what the cheap tier was actually shown. Escalation cannot fix missing input, it
just pays more for the same guess.

## 10g. Audit the instrumentation before believing anything it reports

Two defects found in one pass on 2026-07-21, both silent, both invalidating
conclusions that had already been drawn and acted on.

**1. `rc` from a pipeline is the LAST stage's.**

```python
rc, out = wsl("make build ... 2>&1 | tail -40")   # rc is tail's. Always 0.
```

So `rc != 0` never fired and no compile failure was ever detected as one. Every
failed compile fell through to the hash check and was reported "built, but does
not match". Consequences: the failure taxonomy inverted (functions that never
compiled were filed `near`, i.e. permuter work), and retry feedback was useless
because the model was told "bytes differ" when the real message was
`structure has no member named unk32`. It repeated that same error on all four
attempts because nothing ever told it otherwise. Fix: `set -o pipefail`.

**2. A verification lookup that silently matches nothing.**

`overlay_artifact()` derived `build/<v>/<NAME>.BIN` from the overlay name. For
the MAIN overlay the real artifact is `build/us/main.exe`. The derived string
appears nowhere in `config/check.us.sha`, so
`grep -F <artifact> check.sha | shasum -c` matched no line and MAIN always
reported a mismatch. Nine functions were **unmatchable by construction**: a
byte-perfect answer would still have been recorded as a failure.

The pattern connecting them: a check that cannot report failure, and a lookup
that cannot report success. Neither raises. Neither logs. Both produce a
plausible-looking result forever.

Practical rules:

- Any `cmd | filter` whose exit status you read needs `set -o pipefail`.
- Any lookup keyed on a DERIVED string (artifact path, symbol name, file path)
  needs an audit that the derived value actually exists in the target. See
  `worker_direct.audit_artifact_mapping()`; it is read-only and takes a second.
- Before trusting a metric, ask what its failure mode looks like. If "broken"
  and "working" produce the same output, the metric is not evidence.

And the expensive meta-lesson: **a day of conclusions about model capability
were measured through both of these.** "Compiles but wrong bytes" frequently
meant "did not compile". Plateau claims, degeneration rates and the decision to
switch backends all rest on that data and should be re-derived, not cited.

## 10h. The m2c draft's struct fields are ground truth; models must not rewrite them

Failure ladder observed while getting the OpenCode models productive, each layer
uncovered only after the one above it was fixed:

1. Syntax: modern-C mid-block declarations, rejected by C89 (see the SYSTEM
   prompt's C89 block). Fixed first, dropped `parse error` from dominant to rare.
2. THEN the dominant build error became `structure has no member named unkNN`.

The second is a self-inflicted prompt bug. `tools/m2ctx.py` builds `ctx.c` with
the real struct definitions, and m2c resolves every field access against it, so
the draft's `self->step`, `ent->ext.ILLEGAL.s16[N]`, `->unk24` are correct BY
CONSTRUCTION. But the SYSTEM prompt told the model to "name locals for meaning",
and the models over-applied that to struct fields, renaming a correct `->unkA4`
into a guessed `->unk24` or `->state` that does not exist.

The fix is prompt-only and is the same principle as 10c/10f: harvest, do not
guess. The draft is the harvest. Two rules now:

- Struct-field accesses are copied from the draft VERBATIM; never rename,
  simplify, or invent a `->field`.
- The "name locals for meaning" licence is explicitly scoped to LOCAL VARIABLES,
  which cannot change codegen. It does not extend to fields.

Note what this did NOT require: injecting the ~80-member Entity union into every
prompt. The right context was already present in the draft; the model just had
to be told to trust it. Reach for the cheap "trust the existing resolved
context" fix before the expensive "inject more context" one.

## 10i. m2c cannot type function parameters; give the model the Entity offset map

The struct-field failure in 10h had a root cause one level deeper than "the
model invents fields". Traced on 2026-07-21 by running m2c by hand:

- m2c types GLOBALS from ctx.c, so `g_CurrentEntity->ext.ILLEGAL.u16[0xA]` comes
  out correct.
- m2c CANNOT type a function PARAMETER. `arg0` stays `void*`, so every access
  through it is emitted as a synthetic `arg0->unk24`, `arg0->unk90`. Those are
  not real fields and do not compile.
- Hinting m2c the parameter is `Entity*` does NOT fix it: it still emits
  `->unk24`, because the access WIDTH often differs from the field (e.g. `lbu`
  at 0x24 reads the low byte of the u16 `zPriority`), so m2c will not use the
  field name.

So the model is handed a draft that is half-right (globals) and half-synthetic
(`->unkNN` on parameters), and it cannot translate the synthetic half without
knowing the struct. The fix is to give it the map: `ENTITY_LAYOUT` in
worker_direct.py lists offset -> field for the Entity header (0x00-0x7B) from
include/game.h, injected whenever the function touches an entity, with the rule
"translate `->unkNN` to the field at 0xNN; 0x7C+ is the `ext` union; match the
asm's access width".

Two things this reframes:

- The earlier "copy the draft's field accesses verbatim" rule (10h) was half
  wrong: verbatim-copying a synthetic `arg0->unk24` propagates the error. The
  rule now distinguishes named accesses (keep) from `->unkNN` (translate).
- Injecting a map beats injecting the whole struct. The Entity `ext` union is
  large and per-type; dumping it would bloat every prompt and still not resolve
  a specific access. The compact header map plus the generic `ext.ILLEGAL`
  accessor is enough for the common case, and honest about the hard residue
  (byte-into-halfword accesses) that no map alone fixes.

That hard residue was closed on 2026-08-21. The assembly access opcode supplies
the missing width: signed fixed-point halfwords can use the real
`.i.lo` / `.i.hi` members, while other partial accesses use a typed view rooted
at the real aggregate, such as `((u8*)&self->params)[1]`. The root matters.
`(u8*)self + 0x31` preserves bytes but discards the Entity meaning, and assigning
`self->params` changes a byte store into a halfword store. The worker now performs
this translation before generation when the width is unambiguous and leaves an
explicit unresolved access when it is not. Unambiguous means one width from one
assembly base register: a stack slot and an Entity field can share displacement
0x24, and pooling those accesses would either widen the field or borrow the
stack slot's type.

## 10j. A byte match is the FLOOR. Upstream reviews for STRUCTURE, not bytes

Upstream reviewed this fork on 2026-07-21 and rejected matching code. The
verdict worth memorising: *"Matching is just the very most basic requirement for
decomp."* Every objection was mechanical, and every one is now detected by
`automation/quality_audit.py`:

1. **Fake symbols.** `extern u16 D_80076306;` is really `g_Entities[64].step_s`
   (verified: g_Entities=0x800733D8, sizeof(Entity)=0xBC, 0x2F2E = index 64
   remainder 0x2E = step_s). Declaring a new extern for an address that already
   has a meaning hides structure and is unmergeable.
2. **`ext.ILLEGAL` where a named variant exists.** `ext.ILLEGAL.u16[0]` should be
   `ext.reboundStone.stoneAngle`. **This one was self-inflicted**: the SYSTEM
   prompt had been changed hours earlier to actively recommend the generic
   accessor. We shipped 14 new instances of the anti-pattern (19 -> 33) by
   telling the model to.
3. **Magic bitmask literals.** `drawFlags &= 0xFB` should be
   `&= ~ENTITY_ROTATE`. The struct even names its enum in a comment
   (`u8 drawFlags; // refer to enum EntityDrawFlags`).
4. **Raw casts instead of an existing struct.** A wall of `*(u16*)(entry + 4)`
   where `SubweaponDef* p` gives `p->attackElement`.
5. **Copy-paste duplicates** of functions that already exist elsewhere.

Audit result on our 133 added functions: 39 findings across 19 functions
(18 fake symbols, 14 ILLEGAL, 5 duplicates, 2 magic masks). So ~86% were clean
and the damage was concentrated, but the concentrated part was exactly the part
a reviewer opens first.

**The tooling lesson.** Every one of these is detectable without a human, so
none of them should ever have reached review. `automation/codebase_index.py`
harvests the ground truth once (symbols, Entity layout, 461 ext variants, enum
groups, field->enum comments, 2656 function bodies) into `index.us.json`, and
both the audit AND the prompt read from it. Harvest once, reference everywhere.

**The advice lesson.** The first version of the bitmask check suggested
"DRAW_COLORS / PAD_L1 / ELEMENT_UNK_4" for bit 0x4 because it looked up the bare
value across the whole codebase, where ~50 constants share it. Wrong advice is
worse than silence: it invites picking a plausible wrong constant. Scoping by
the struct's own `// refer to enum X` comment makes the answer unique
(ENTITY_ROTATE) and is authoritative rather than guessed.

**The framing lesson, and the expensive one.** Every metric this project
optimised was "does it match". That target was measurable, automatable, and
insufficient, so the harness got very good at producing byte-identical code a
maintainer will not merge. When choosing what to measure, ask what the ACCEPTING
party checks, not what is easiest to check.

## 10k. Ask "does this already exist?" BEFORE decompiling anything

An independent expert audit (blind: given no prior findings) reached a verdict
neither the maintainer's review nor our own audit had reached:

**75 of 132 added function bodies (57%) were byte-identical, modulo comments and
whitespace, to code already in this repository.**

`src/st/` deduplicates by design. One implementation lives in `src/st/<name>.h`
and each stage's `.c` is a shim:

```c
// src/st/rcen/st_common.c -- the ENTIRE file
#include "rcen.h"
#include "../st_common.h"
```

25 stages do this. We wrote **707 lines** into `src/st/rno0/st_common.c` and
**429** into `create_entity.c`, re-deriving what a one-line include provides.
The copies carry the evidence: dead `#if defined(STAGE_IS_NO2)` branches in an
RNO0-only file, an upstream "BUG: Array out of bounds" analysis comment
reproduced verbatim, and upstream's doc comments replaced with terser
paraphrases. A maintainer reads that as their own work laundered back at them.

Worse, the near-copies were REGRESSIONS: `TERMINAL_VELOCITY`/`GRAVITY` replaced
by `0x5FFFF`/`0x4000`, `DRAW_HIDE`/`PRIM_GT4` replaced by `8`/`4`, `static`
dropped (creating new globals), m2c masks reintroduced.

**Our own audit tool could not see any of it.** `find_duplicates` built its
corpus from `(REPO/"src").rglob("*.c")` — `.c` only. Every shared implementation
is a `.h`. So it reported 5 duplicates against a true 76. One glob character
hid the largest defect in the project.

Three lessons, in order of value:

1. **The first question in any decomp is "does this already exist?", not "can I
   match this?"** The harness now runs `shared_implementation()` before
   generating and refuses re-implementation outright. Checking is nearly free;
   the omission cost ~57% of the output.
2. **A checker's CORPUS is as important as its rules.** The duplicate rule was
   correct and well-tested; it was simply pointed at the wrong file set, and a
   rule that cannot see the evidence reports clean. When a check reports far
   fewer hits than expected, suspect its inputs before trusting the result.
3. **Blind review finds what primed review cannot.** The auditor was given no
   list of suspected defects. Handed one, it would likely have confirmed the
   four classes we already knew and never questioned the corpus. Independence is
   what produced the finding, so do not brief the reviewer on the answer.

## 10l. A name is not a type, a declaration is not globally interchangeable, and order matters

Task #240 exposed three ways a mechanical symbol resolver can produce a
plausible wrong fix:

- `unk24` is only an offset-like spelling. On `Entity*` it can name
  `zPriority`; on `Primitive*` it is unrelated storage. Resolve the active
  declaration at each access, including nested shadowing, and mask comments and
  literals before replacing only proven spans.
- A declaration with the same name in a shared header can have a different type
  from the overlay-local object. Prefer same-overlay declarations and
  definitions, and preserve the rejected declaration generation when compiler
  evidence forces a correction. A file-scope `static` definition is never a
  source for an `extern` in another translation unit.
- A declaration later in the destination C file is not visible at an earlier
  replacement site under this C89 compiler. Isolated scoring must evaluate
  visibility at the stub insertion point, not over the whole translation unit,
  and must follow only the quoted-header graph reachable before that point.
- A candidate artifact is a complete translation unit even when only one
  function was harvested. Declaration completion must scan every preserved C
  function in that artifact, because an older sibling can retain a C89 implicit
  call that the real compiler accepts but the permuter typemap cannot mutate.
  Repository prototypes remain authoritative; when none exists, a non-static
  definition provides an exact prototype, while a static definition remains
  confined to its own translation unit.

All three failures passed a name-only check. The compiler was the cheap oracle
that separated proof from resemblance, so mechanical repair must remain
dry-run-first and compile-gated.

## 11. Probe the environment; never assert it from documentation

On 2026-07-21 the orchestrator told the operator a cli fleet could not run under
WSL, because `ORCHESTRATOR.md` said "OpenCode | Windows native, `opencode.CMD`".
The operator had already been running OpenCode inside WSL that day. The doc line
was a snapshot of one install, restated later as a property of the system.

Two distinct errors, worth separating:

1. **Reasoning from a doc instead of the machine.** A table row records what was
   true when someone wrote it. Environments change without the doc changing.
2. **Reporting an inference at the confidence of an observation.** The claim was
   phrased as "would almost certainly fail". Nothing had been run.

Cost: a fabricated blocker, and a recommendation to take a slower path around a
problem that did not exist.

The rule: an environment claim (a binary exists, a path resolves, a service
answers, a flag is supported) is only reportable if something was **run** to
establish it. If it cannot be run right now, say so and label the claim a guess.

Practical consequence, and why `opencode_preflight` exists: build the probe
instead of arguing about the answer. It is cheap, spends no quota, and settles
the question. Prefer a tool that reports what is true over a document that
asserts it. Doc rows describing the environment should point at the probe rather
than restate its result, which is why that row now reads "never assume; run
`opencode_preflight`".

## 12. Never derive the reference data from the work it is meant to check

`automation/codebase_index.py` originally read the working tree. That is a
circular dependency, and it was not theoretical:

- `src/boss/bo6/us_39144.c` declares `extern u16 D_80076306;`. Built from the
  working tree, the index's `declared_globals` listed that symbol as
  legitimately declared, so the check whose entire job is to flag invented
  symbols **suppressed its own warning**.
- `functions` feeds the "precedent" block in the model prompt. Built from the
  working tree, a model could be handed our own unreviewed output as the
  example to imitate, which launders a one-off mistake into a house convention.

The index now reads a git ref (`UPSTREAM_REF`, tracking `upstream/master`) via a
single `git cat-file --batch`. Two deliberate exceptions, both non-circular:
`unmatched` comes from `asm/`, which is extractor output from the original
binary, and `shared_impls.our_copies` is an explicit upstream-versus-working-tree
diff, where the difference IS the finding.

After merging upstream, re-point `UPSTREAM_REF` at `upstream/master`, never at
our `HEAD`. HEAD contains upstream's work plus ours, so indexing it restores the
exact circularity the constant exists to prevent.

## 13. "Is this a duplicate?" needs three states, not two

The first duplicate scan asked whether a file existed and concluded that rno0
had added nothing. It had added 708 lines. Upstream ships
`src/st/rno0/st_common.c` too, but upstream's is a 71-line `INCLUDE_ASM` stub
and ours is a full private implementation. Classifying on **presence** hid the
`stub -> private_impl` transition, which is the actual defect.

Three states are needed: `shim` (includes `../<stem>.h`), `stub` (more
`INCLUDE_ASM` than function bodies), `private_impl` (the reverse). Judge on the
transition from upstream's state, not on presence.

This also corrected the headline number. An audit reported "76 of 132 functions
are duplicates". Measured against upstream properly: **55 private
implementations are upstream's own** (rno3/water_effects 894 lines, mad/collision
568, nz1/e_breakable 323) and are not defects at all. Ours was 9 files, all in
rno0. A checker that flags upstream's own architecture files 17 false positives.

## 14. A shim is blocked by placement far more often than by code

Four independent blockers, every one observed in a real build. Ask all four
before touching the C:

1. **Nothing shims it.** `shimmed_by == []` means there is no shared
   implementation to defer to.

   **CORRECTED 2026-08-02: `e_blade` and `e_gurkha` were named here as examples
   and they are NOT in this class.** Both headers exist and `no2` and `np3`
   shim them. The error was in `codebase_index.py`, which matched shims by
   FILENAME (`src/st/*/<stem>.c`), so any header shimmed from a differently
   named file looked unused. `entity_lock_camera.h` is the extreme case: 20
   stages shim it, all from a file called `e_lock_camera.c`, and it reported
   zero.

   The rule now matches on what a file INCLUDES. Before trusting
   `shimmed_by == []`, confirm the header genuinely has no includers, because
   this blocker is the only one of the four that says "do not try", and a false
   positive here is unfalsifiable in practice: nobody re-tests a documented
   impossibility.
2. **The stage needs functions the shared header lacks.** rno0's giantbro
   translation unit defines 22 functions against the shared header's 15, so it
   can never be a *pure* shim. It can still be a shim plus the extras, which is
   how the file should be structured.
3. **Uninitialised statics with no `.bss, <stem>` splat segment.** This is the
   one that looks like a code bug and is not. Shimming rno0/giantbro_helpers
   linked cleanly and every single instruction was correct; 50 regions differed
   and all 50 were relocations, with the overlay exactly 124 bytes too large
   (5 static s32 plus `STATIC_PAD_BSS(104)`). np3 shims the same file
   successfully because its config says `- [0x53378, .bss, giantbro_helpers]`,
   and the shared statics are named `D_801D3378` for exactly that reason. rno0
   has one undifferentiated `- [0x53EB8, bss]`, so the storage landed at
   0x801D3EB8 instead of rno0's real 0x801D4AC8 and shifted every later address.
   No amount of rewriting the C could ever have fixed it.
4. **Initialised data with no `.data, <stem>` splat segment.** rno0/e_particles
   passed blockers 1 to 3 and still failed: the shared header emits
   `g_ESoulStealOrbAngles`, rno0 keeps `.data` in an unnamed blob at 0xE20 that
   emits it too, so both land in the overlay. rno0's values differ from the
   shared ones besides (0x0597 repeated against 0x0820, 0x0840), making it a
   content difference and not only a placement one.

`shim_viable()` in `codebase_index.py` answers all four before a build. It
predicts; it does not prove. The build is still the oracle.

### 14a. When the diff is all relocations, stop reading the C

If a failing overlay's differences are dominated by address halves shifted by a
constant, and the artifact's size is off by that same constant, the fault is
section placement. Compute it directly: diff `build/us/<OVL>.BIN` against
`disks/us/ST/<OVL>/<OVL>.BIN`, group the differing bytes into runs, and map each
run through `build/us/<ovl>.map`. If every run is a `%hi`/`%lo` pair differing by
one fixed delta, no C change will help.

## 15. `extern <type> D_<addr>;` is upstream's own convention

An audit flagged 8 "fake symbols" in `src/boss/bo6/richter.c`. Upstream then
decompiled `func_us_801B5A14` independently and used **exactly the two externs we
had used**, `D_us_801CF3C8` and `D_us_801CF3CC`.

The criterion is not "does the name look invented". It is **does that address
already have a name in the symbol table**. Checked against
`config/symbols.us*.txt`, none of richter.c's seven externs name an
already-named address, so none of them are defects. Naming an address that is
already named is the real error, and it is a much narrower thing.

The genuine instance of the real defect was elsewhere and cost a broken build:
`extern u32 RCEN_PrizeDrops;` in `src/st/rcen/e_shaft.c`. Upstream canonicalised
the symbol by dropping the per-overlay prefix, and our prefixed name stopped
resolving. The extracted asm was authoritative and settled both the name and the
type at once:

```
lui   $v0, %hi(PrizeDrops)
lw    $v0, %lo(PrizeDrops)($v0)
andi  $v0, $v0, 0x4
```

It names `PrizeDrops`, and `lw` is a 32-bit load. **Read the asm before renaming
or retyping anything.** It answers both questions without a build.

## 16. A character class matches newlines, and a regex audit is still code

Two defects in `shim_viable`, both of which produced confidently wrong verdicts:

- `^\s*static\b[^;=]*;$` was meant to find uninitialised statics. `[^;=]`
  matches newlines, so it ran from a function's opening line to the first `;`
  in its **body**. `static void PrizeDropFall2(u16 arg0) {` was read as storage,
  inventing five phantom bss objects in a header that has none. Fix: `[^;=()\n]`.
- Initialised statics were counted as bss. `static u16 tbl[] = {1,2};` is
  `.data`. Conflating them called `e_collect` bss-blocked when it reaches `.bss`
  not at all.

Also honour version guards. `e_particles.h`'s only static sits inside
`#if defined(VERSION_HD)` and does not exist for the US build, so counting it
blocked a file over storage that is never emitted.

The general rule: a checker is code and earns the same scepticism as the code it
checks. When it reports something surprising, print what it actually matched
before believing it. Both of these were found that way in one command.

## 17. A byte-identical match can still name the wrong thing

`BO6_RicEntitySubwpnCross` contained `self->ext.holywater.timer = 50;` in a
Cross Boomerang state machine whose other twenty `ext` accesses all said
`crossBoomerang`. `ET_HolyWater.timer` and `ET_CrossBoomerang.timer` are both
`s16` at ext+0x00, so the two spellings compile to the same instruction. Every
byte-comparing check passed it, forever, by construction.

The tell was not in the bytes but in the surrounding text: one access disagreed
with twenty. `check_ext_variant_outlier` in `automation/review_checks.py` looks
for exactly that shape, and only fires when one variant holds at least 80% of a
function's accesses and another appears exactly once.

The general principle: **the checks that compare against the binary can only
find defects the binary knows about.** A union member name, a parameter name, a
comment, and a `static` qualifier are all invisible to the oracle. Those need a
different kind of check, or a reader.

## 18. Identify an entity by its slot, not by its neighbours

`func_us_801C8590` used `ext.ILLEGAL.u16[0]` as a frame counter. 57 named ext
variants begin with a timer at that offset, so name affinity was hopeless, and
the first guess reached for `ext.vibhutiCrash` purely because
`BO6_RicEntityCrashVibhuti` sat next to it in the file.

Adjacency in a source file means nothing. Adjacency in the DISPATCH TABLE means
everything, because the table is the game's own index. BO6's `D_us_8018158C`
reads `AguneaCircle, AguneaLightning, THIS, HitByDark, HitByHoly`, and RIC's
equivalent table reads `AguneaCircle, AguneaLightning,
CrashReboundStoneParticles, HitByDark, HitByHoly`. One positional match against
a table both versions share, and the answer is certain rather than plausible.

Procedure, when an entity function's type is unknown:

1. `grep` the overlay's `data/*.s` for the function name; it will be a `.word`
   in a pointer table.
2. Find the same table in the version this overlay was derived from (BO6 mirrors
   RIC, rno0 mirrors no0, and so on).
3. Read off the counterpart at the same index. Its `ext` variant is yours.

## 19. `static` is a linker question, and the C sources do not answer it

Five reviewers were asked to flag functions that dropped `static` relative to
their shared header. One flagged `StepTowards`, reasoning that nothing in the
overlay referenced it. Nothing in the *C* did. `src/st/rno0/unk_4F968.c` still
holds `INCLUDE_ASM` stubs that `jal StepTowards` across the translation-unit
boundary. Adding `static` broke the link immediately.

A `grep` over `src/**/*.c` is structurally blind to this: the callers are
assembly. Before narrowing any symbol's linkage, resolve it the way the linker
will, which is what `check_linkage_vs_asm` does: scan the overlay's `.s` files
for `jal <name>` and `.word <name>`, map each hit back to the `.c` that
`INCLUDE_ASM`s it, and require every owner to be the defining file.

This generalises past `static`. Any reasoning of the form "nothing uses this"
is only as good as the corpus searched, and in a decomp mid-flight that corpus
is half C and half assembly.

## 20. Decide what NOT to automate, and record the measurement

Four candidate checks were written and run this session before being deleted,
each because it was measured rather than imagined:

| candidate | hits | real | why deleted |
|---|---|---|---|
| m2c register names (`temp_s0`) | 78 | 0 | upstream uses `var_s1` in 62 of its own files |
| noise comments | 6 | 1 | `// unused` and `// Empty stub` are content |
| bitmask name affinity | n/a | n/a | picked `DRAW_COLORS` over `ENTITY_ROTATE`, and flagged a local |
| "same as X except Y" comment diffing | n/a | n/a | needs a reader to judge what "except" covers |

A check that is mostly wrong is worse than no check, because it teaches people
to skip the output, and then the true positives go with it. The cost of finding
this out is one run, so run it before shipping it.

The corollary is the rule now enforced in `quality_audit.py`: **a finding whose
exact line exists verbatim upstream is not our finding.** That single rule
retired an entire category of argument, because most false positives here turn
out to be upstream's own conventions measured against a standard upstream never
adopted.

## 21. `ast.parse` is not a test, and a diagnostic must not be able to kill its host

Adding a startup guard to the MCP connector took the connector down. The guard's
job was to prevent a broken connector.

The code was syntactically perfect, so `ast.parse` passed. It referenced `sys`
and `Path`, and the module imported neither. The insert that was supposed to add
them was conditional on finding `from pathlib import Path`, which the file did
not contain, so it silently did nothing and reported success. Every check run
was a check of the wrong property.

Two rules, both cheap:

**Import it, do not just parse it.** Syntax checking cannot see a `NameError`.
When the real dependency is unavailable (here, the `mcp` package is not in the
sandbox), stub it and import anyway:

```python
fake = types.ModuleType("mcp"); ...
sys.modules.update({"mcp": fake, "mcp.server": srv, "mcp.server.fastmcp": fast})
import sotn_cmd_mcp            # now the NameError would actually fire
```

This is the same failure as the `args.include_deferred` incident: `py_compile`
could not see an unregistered argparse flag either, and five workers died.

**Wrap any startup diagnostic in `try/except Exception`.** A check that reports
a problem is worth having; a check that CAUSES one is strictly negative. If the
cross-check cannot run, it should say so on stderr and let the server start.

### 21a. An allowlist is not an interface

The same change exposed a second trap. The connector has two surfaces:
`commands_client.REGISTRY` decides what is *permitted*, and the `@mcp.tool()`
decorators in `sotn_cmd_mcp.py` decide what is *callable*. Adding `git_push` to
the registry alone made `list_allowed` truthfully report 18 commands including
it, while it remained impossible to invoke. The connector looked correctly
updated and was not, and it cost a restart to find out.

When adding an action, update both, and confirm by CALLING it rather than by
listing it. That is what the guard now checks automatically.

## 22. An isolated function score does not prove stack or jump-table placement

`BO6_RicStepCrouch` compiled instruction-for-instruction against its isolated
target with zero reported stack differences. The full link still failed. Two
properties had been normalised away by the scorer:

- the target reserves a 0x40-byte frame, while the candidate reserved 0x18;
- the target jump table begins at `0x801A6AC4`, but a normal C `switch` aligned
  the generated table to `0x801A6AC8` and shifted every later BO6 symbol.

The linked `asm_diff` exposed both immediately. A static computed-goto table
marked `ALIGNED4` emitted the same dispatch instructions while preserving the
four-byte table boundary. A volatile ten-word local restored the frame without
emitting runtime instructions. The resulting build verified 81/81.

Treat an isolated score of zero, or a score containing only relocation aliases,
as permission to build, never as proof of a match. For a function with a jump
table or an unexpectedly large frame, inspect the linked diff on failure before
changing the body. Section alignment and concrete stack immediates are outside
the isolated scorer's guarantee.

## 23. Retained assembly is evidence; the live stub is the authority

This fork retains many individual `nonmatchings/*.s` files after their C bodies
land. `progress_table.py` treated every surviving file as an active stub and
undercounted the tree by 13 functions, including the already-landed BO6 entity
factory. The corrected count is 6372 of 6561 functions, with BO6 at 192 of 237.

For an individual function, ask whether a path-aware live `INCLUDE_ASM` still
owns that symbol. A same-named assembly file in another overlay is not evidence
about this one. Configured whole-file assembly and `.NON_MATCHING` symbols remain
authoritative negative evidence. `source_index.py` now supplies this boundary to
both progress reporting and twin discovery.

The inverse lesson unlocks mechanical twin work. A donor's extracted `.s` often
disappears or becomes stale precisely because the donor matched, but its current
`build/us/<source>.c.o` is fresh compiler evidence. `asm_delta.py` now
disassembles that object when no distinct donor listing exists. On the remaining
BO6 set this changed the transplant scan from 36 unresolved map cases to 22
structural or scheduling drafts that can be generated and inspected without a
model or a manual port.

## 24. A zero-exit compiler pipeline can still have rejected the C

The PSX compile command is a shell pipeline. Without `pipefail`, its exit status
comes from the final assembler, not from `cc1-psx`. The compiler can diagnose an
undeclared identifier, emit partial assembly, and fail while the assembler still
returns zero and leaves a plausible object. Decomp-permuter previously accepted
that object and assigned it a numeric score.

That produced four confident but false measurements during the first adaptable
draft sweep: `TryShoot` 500, `TryThrow` 1400,
`EntityJackOBonesDeathParts` 1260, and `DrawLaserRing` 1200. Those scores are
retracted. Their raw receipts remain archived because the stderr is the evidence
that exposed the defect.

The vendored compiler boundary now captures both output streams. A successful
permuter compile is silent; any diagnostic output or nonzero exit removes the
temporary object and returns compile failure. Test both sides of this boundary:
a wrapper that writes an object, prints an undeclared-symbol diagnostic, and
exits zero must fail, while a silent zero-exit wrapper must return its fresh
object.

Near-twin bodies often depend on file-local arrays and step enums that do not
travel with the function. The transplant scorer derives exact extern types and
numeric enum values from the donor's file scope. These declarations are labeled
score-only because they make isolated compilation honest but do not prove the
target symbol relationship. Function locals are removed from the dependency set
before donor globals are considered; otherwise a same-named donor global creates
noise such as an unnecessary `extern unused[]`.

Once the candidate compiles, a second safe normalization is possible. If stack,
reordering, insertion, and deletion penalties are all zero, paired MIPS adjusted
`%hi` and `%lo` rows identify the exact target address for an unresolved donor
symbol. Resolving that address through the overlay map and compiling once more
with the concrete `D_us_*` label distinguishes a relocation-name residue from a
code difference. Both receipts are retained and linked. The normalized zero is
still only permission to build; section placement, jump tables, and the full 81
artifact oracle remain outside the isolated score.

Three dependency details determine whether that score is honest. First, an
unsized donor array cannot be declared merely as `extern T name[]` when the body
uses `LEN(name)` or `sizeof(name)`. Count the donor's braced initializer and emit
the exact compile-only extent. Second, declarations guarded by `VERSION_PSP`
must not enter a US score. An `extern s32 E_ID(NAME)` from that branch expands to
an ordinary US enum member and can conflict with the enum constant. Third, an
enum declared inside the transplanted function is already self-contained. A
generated `#define INIT 0` before that body rewrites `INIT = 0` into invalid
`0 = 0`. Remove local enum members from the dependency set just like local
variables.

Queue identity is also part of compiler identity. `EntityShaft`,
`EntityBreakable`, and `EntityUnkId1B` each name more than one US target. A scan
that groups by the bare function name either guesses the wrong assembly or skips
real records as ambiguous. Carry the overlay from the queue ID through stub
lookup, import and scoring. In the 2026-08-18 sweep this turned three ambiguous
rows into six exact structural not-twin verdicts.

Finally, preserve both output streams from import. The importer prints progress
on stdout and its useful parse failure on stderr. Selecting stdout with an
`or stderr` fallback discarded the diagnostic precisely when it mattered. Join
the streams in the durable receipt, while keeping the display free to show only
a short summary.

Exact identity has to survive every public route, not only the path used during
the first measurement. Fixing scored scan while ordinary scan, batch apply or
live supervisor landing still passes a bare name leaves the same bug one command
away. Exercise repeated names through each route with their full queue ID. A
safe bare lookup returns no target when more than one stub exists.

Filesystem set differences do not establish process ownership. Between an
import and a later directory listing, another same-name import can create a
newer directory. Selecting the newest entry can score and archive the other
process's evidence while leaving the intended import live. The importer already
knows the directory it created, so print that exact path in a success receipt,
validate it beneath the work root, and pass it directly to every later step. A
same-name lock protects cooperating score calls, but the receipt is what makes
ownership true even beside an ordinary importer.

A compiled object is evidence only for the dependency state that produced it.
Comparing its timestamp with the C source and one shared header is incomplete:
any direct or transitive include can alter declarations, macros and codegen.
Use the build system's dependency database and reject the object when any
recorded input is missing or newer. The regression must change an included
header while leaving the C source older, because a source-only test proves the
weaker rule rather than the real boundary.

An aligned operand proposal must be a function, not a relation. If the same
donor symbol or numeric value maps to two target values, retaining the last row
creates a destructive rewrite that still looks position-proven. Mark the pair
structural-near, preserve the conflicting proposals as diagnostics, and emit no
automatic map. Runtime-table proof needs the same discipline: filter inactive
PSP branches before using `EntityUpdates` ordinals to authorize a US enum name.

A programmatic queue pass must report every exact record it examined. Silently
dropping ready twins and structural not-twins forces the operator to reconstruct
the missing accounting by hand. It must also return failure when any import,
debug, archive or restoration step fails; one numeric score elsewhere cannot
turn an incomplete sweep into a successful one.

## 25. Declaration recovery must parse C, not physical lines

The first low-score publication pass exposed two distinct false declarations.
`DrawLaserRing` already had a `static void` definition in its seed, but the
writer recognized only a one-token same-line declaration and added
`extern int DrawLaserRing();`. The real SDK declaration of `RotTransPers4` spans
several lines, so line-oriented grep missed it and added
`extern int RotTransPers4();`. `EntityRelicOrb` repeated the same failure with
its static `BlinkItem` definition and the multiline `LoadTPage` prototype.

These were not candidate failures. They were evidence-construction failures.
Declaration lookup now uses grep only to identify candidate files, then parses
complete declaration spans in Python. The recognizer accepts storage qualifiers,
multiword and pointer return types, balanced multiline arguments, static
definitions and multiline externs while rejecting call expressions.

A repair tool also needs an ownership boundary. Adding missing declarations to
an old generated block cannot remove a conflicting line already inside it.
Current blocks therefore carry an explicit end sentinel. The retrofit recognizes
that format and the older blank-delimited writer format, removes only the
writer-owned prelude, and regenerates it from the clean body. If the old boundary
is ambiguous it refuses to guess. The repaired seed becomes a new immutable
generation; the old bytes remain in history as the evidence for the defect.

The destination check must model the compiler's lexical view, not search the
whole file. A definition below an `INCLUDE_ASM` replacement is invisible above
it, while a declaration in a quoted header reachable before that replacement is
already visible. Treating the first as visible omits a required extern; ignoring
the second can add a duplicate declaration whose import qualifier changes
codegen. Both occurred during the 113-function receipt cleanup and made only
RNO1 and RNO4 fail despite every extracted function body remaining unchanged.

A score receipt's prefix is compile evidence, not source text to paste and not
trash to discard. Re-run the existing destination-scope resolver over the raw
receipt, retain only dependencies still required at the exact insertion point,
and let the source-write boundary accept only validated declarations plus one
exact function. Repairs must replace that owned span surgically so an unrelated
working-tree edit survives. Archive the raw receipt and final landed body
separately; a final full oracle can prove a documented source normalization
without pretending the two texts were identical.

After that repair, `DrawLaserRing` compiled at isolated score 0 and still changed
the linked RNO0 checksum. That is the useful final separation: the declaration
defect was fixed, and the preserved candidate was then proven to have a distinct
link-context mismatch. Rebuilding the same body again would add no information.
Restore the fully green oracle, preserve the linked miss, record its terminal disposition, and
move on to a different method or a later advanced-worker sample.

## 26. A branch opcode match is not a branch target match

`func_us_801C7F24` exposed a false isolated score 0. The candidate and target
both contained `bnez v0` at file offset `0x4807c`, but the candidate jumped
nine instructions while the target jumped 27. The old vendored permuter replaced
every local destination with `<target>`, assuming semantic equivalence before
the binary oracle had established it. The full build correctly rejected the
candidate, and pre-restore relocation diagnostics localized the single differing
word as `0x14400009` versus `0x1440001b`.

Keep local branch destinations in the score. Once that normalization was
disabled, the same candidate scored 5 and the explicit `break` form scored 0.
Exposing the targets also reached a dormant parser bug: objdump emits
`R_MIPS_26` addends such as `1c8` as bare hexadecimal, which `int(value, 0)`
rejects. Parse that relocation shape as hexadecimal and retain the addend. Both
behaviors have direct regressions in `automation/test_permuter_settings.py`.


## 27. Overlay VRAM is not a global symbol namespace

US overlays reuse the same virtual address range. A reverse map built by merging
every `config/symbols.us.*.txt` file therefore turns an address collision into a
false alias. This made BO5 data at `0x801806C0` look like BO0's
`g_EInitBloodyZombie`, and made RNO1 data at `0x801817E0` look like RNO0's
`g_goldCollectTexts`. Renaming either would have replaced an unknown with a
confidently wrong semantic name.

The codebase index now preserves reverse maps per symbol-file scope in addition
to its compatibility-wide map. A source audit derives `bobo5` from
`src/boss/bo5`, `strno1` from `src/st/rno1`, and consults only that overlay
plus the global symbol file. A raw address is a name candidate only inside the
binary whose symbol table owns it.

## 28. Duplicate evidence is keyed by translation unit, not function name

Many overlays intentionally reuse names such as `func_801CDD00`. Storing the
audit scope as `function name -> body` silently retained only the last file and
hid 46 live duplicates in the 113-function batch. The identity of a function in
this repository is at least `(source path, function name)`.

An exact duplicate is also not automatically an immediately removable defect.
A shared header may emit data whose splat boundary is not calibrated, or a
mixed translation unit may still contain assembly stubs that prevent replacing
the whole file. Conversely, a target-specific copy may have no shared header to
include yet. `automation/duplicate-provenance.us.json` records both target and
donor body hashes, the structural disposition, and the roadmap owner. The
quality audit accepts that routing only while both bodies remain exact and the
entry still points to #264. Any source or donor change invalidates the record
and restores the finding.


## 29. Shared-header peer evidence must follow exact current paths

The shared-implementation index answers two different questions from two
different provenances. Upstream state says whether a private implementation is
normal in the baseline. Worker safety checks inspect the files that exist in
the current tree. Reusing upstream shim paths for both silently loses local
shims, especially after this fork converts a stub before upstream does.

Resolve quoted includes relative to their translation unit. In
`src/st/are/e_breakable.c`, `#include "e_breakable.h"` names
`src/st/are/e_breakable.h`, not the shared `src/st/e_breakable.h`.
Conversely, a shim may have a filename unrelated to the shared header, so
filename matching alone is insufficient. The index therefore records exact
`working_shim_files` separately from upstream `shim_files`.

Do not inspect an arbitrary prefix of peers. The first six alphabetically can
legitimately need no local tables while a later peer demonstrates the
stage-data obligation. Read the complete bounded peer set. Tests for the
structural blocker use a synthetic stage without a named data segment, while a
separate live population assertion records which real stubs are currently
approved for shim deferral. This keeps a splat-config improvement from turning
a previously correct regression into stale policy.

## 30. A measured finding is a work order, not a paragraph

On 2026-09-14 `compare_matched` named exact checkable upgrades (1 ILLEGAL
row, 3 raw-`D_` rows, 1 upgradable field) and the lead recorded them as prose
in the roadmap instead of fixing them. The owner corrected this: any
improvement, fix or correction the harness can name precisely must be worked
promptly, not filed as narrative. A roadmap note may track the work; it may
never substitute for it.

Two metric defects surfaced while working those rows, and both changed the
tool rather than the verdict:

- Name matching is offset-blind across platforms. The single "upgradable"
  field compared our PSX `HitDetection` against upstream's SATURN twin, where
  the same-role attacker pointer sits at 0xB4, not PSX 0xB8. Renaming from
  that evidence would have been wrong; both trees agree the slot is `unkB8`.
  `compare_matched` now prefers the exact overlay, then any non-Saturn body,
  and counts Saturn-only twins as skipped rather than comparable. Discovery
  (`harvest`) still surfaces Saturn leads for unmatched work.
- File attribution must follow the record's overlay. A lexical worktree hit
  list puts `src/saturn/` first, so one US record compared Saturn's port
  against upstream PSX and reported a phantom row. Both sides now resolve
  through the record's own overlay before falling back.

## 31. Loop calls need their own temp kind, not a materialize exemption

Per-iteration `jal` lowering was attempted as a long variant sweep on top of
the landed loop support and every variant was reverted. The two broken
invariants, both load-bearing:

- The call path pops every volatile after each `jal`. Loop-carried
  registers are exactly the volatiles that must survive, so exemptions either
  corrupted carriers or refused every call site.
- `_define` assumes one value per destination per pass. A call result fresh
  each iteration fights that assumption both when routed through `_define`
  (stuck state) and around it (corrupted carriers).

Secondary: admission could not tell declared from declared-and-loop-safe
without threading callee facts through `loop_regions`, and that threading
fought the receiver path. A probe series confirmed each point before the
revert; the tree is clean at the join commit. Next attempt starts from a
call-free loop corpus with a dedicated per-iteration call-result temp, not
from re-tuning. Full evidence: `docs/loop-call-outcome-2026-09-16.md`.

### September 15 review: retraction and implemented control

The previous section records the failed attempt, but its diagnosis is partly
retracted. Loop carriers need not be volatile; volatile register values must
be invalidated at a call. The missing distinction was persistent C storage
versus the interpreter's currently valid value. `_define` may assign the same
storage repeatedly, and the existing call-result temporary works when its
assignment executes at the call site each iteration.

`search_target_renderer.py` now discovers actual live-ins through ordinary
lowering, uses separate storage bindings, and checks the backedge against
the entry requirements. Declared direct and API calls share the ordinary ABI
checks. No volatile, argument-home-word or HI/LO exemption exists.

Loop tests must also prove instruction timing, not merely final arithmetic on
nop-slot examples. Review reproduced an infinite loop from a latch operand
overwritten in its delay slot, a zero-trip exit that skipped its delay-slot
effect, and a loop-load `NameError`. Predicates now snapshot before the slot;
join initialization stays at the branch; initialized live-outs survive both
zero-trip and executed exits. Regression executables run with timeouts so a
wrong loop cannot hang the suite. Nonlocal exits and loop stack writes refuse
until their state joins are implemented. The full outcome and remaining
coverage limits are recorded in the linked outcome document.

### Multi-exit joins: shared continuation with per-exit breaks

Single-exit lowering assumed one break site, so any loop with two forward
exits refused multi-exit even when every exit left at the same continuation.
The region now records the full exit list and admits the loop only when all
exits share one target; the existing nonlocal-exit check then requires that
target immediately after the loop. Each exit lowers to its own predicate
snapshot, delay slot and break, and the final state keeps only bindings valid
on every exit path plus the latch exit. Split continuations still refuse
multi-exit, and join-plus-multi composition stays refused until each shape is
proven separately. Fixture proof is host-executed do-break and while-form
loops with either break firing, plus region tests for admission and each
refusal. Full-pool effect is recorded in the linked outcome document.

### In-loop returns reuse the ordinary return checks

An in-loop `jr $ra` needs no new value kind: it is a return-exit. The
ordinary return already requires an intact return address and restored
callee-saved state, which is exactly the condition that makes an early return
valid, so the same helper lowers path ends and loop-body sites. Later
straight-line code in that segment is dynamically unreachable and marked
visited rather than lowered. Indirect jumps and control delay slots refuse.
A control slot can also break the enclosing join shape first, which correctly
reports branch-in-loop at the earlier site. Full-pool effect is recorded in
the linked outcome document.

### Nested loops share ancestor carrier storage

A nested loop that installed its own carrier temporary for a register the
outer loop already carried broke the outer backedge check: the outer binding
changed to the inner temporary, so entry and backedge bindings disagreed and
every nested render refused. The fix reuses ancestor carrier storage when the
register is already materialized, so all levels read and write one binding
and each level backedge check passes independently. Ancestor materialize
maps, the active region and the loop flag save and restore around the nested
call with the same stack discipline as temporaries. Inner spans with branches
that escape the span stay refused as nested-loop until deeper composition is
proven; the first new evidence is a host-executed nested counter.

### Jump-over-else joins carry temps on both arms

Every branch-in-loop file in the pool involves an unconditional forward
jump, not a bare-if shape failure: the dominant shape is a then-arm ending
in a jump over an else arm. The dual-arm merger declares join temps without
initialization and assigns them at each arm end. Reusing the bare-if merger
is unsound there because its pre-init protocol needs an empty taken arm
whose texts exist before the fork. The admitted jump itself must be skipped
in the main control scan like the head, or the construct refuses itself.
Full-pool effect is recorded in the linked outcome document.

### Paired HI/LO triples need no carried state

Multiply and divide latch HI/LO without emitting C, and each mflo/mfhi
folds the product into an expression inline, so a producer consumed later in
the same straight-line iteration is already sound: no value crosses the
backedge. Admission only checks pairing (every consumer preceded by a
producer, every producer followed by a consumer) and refuses any fork, exit,
return, nesting level or call in the span, since each would let the triple
leak across iterations or clobber it. The backedge check needs no change
because the model triple never enters a required binding. Full-pool effect
is recorded in the linked outcome document.

### Sibling fallback needs consensus, not first-wins

Projecting the first declared sibling silently picks one side of a
conflict, so data, global, linker and callee fallback require one
signature across every declared sibling, mirroring the function combiner.
Static sibling definitions poison like unsupported shapes. Sibling scopes
are archived exactly when a referenced member misses from the owning unit,
not only when the function itself is missing, since declaration-ready
functions are the ones blocked on data. The archive replay needs no
change: sibling artifacts already verify generically.

### Missing symbols live one scope wider than the overlay

Same-overlay scans cannot find stage-common helpers: AnimateEntity lives
as a body in src/st/animate_entity.h and SetStep, SetSubStep and the
collision routines live in src/st/st_common.h, called from stage and boss
overlays alike without declaration. Extending the header mention scan to
top-level shared stage headers keeps the same caps, consensus and static
poison; PSP variants stay excluded as other-platform signatures. Names
shared across scopes with different signatures, like the one-arg shared
SetStep against two-arg static copies, refuse as ambiguous instead of
adopting the wrong entity.

### Additive scopes must degrade, never fail

Widening the header mention scan to shared stage headers overflowed the
mention cap on popular names and turned fourteen previously successful
captures into errors. New scopes gathered as fallback must skip on bound
overflow and keep the old verdict: the cap bounds cost, and exceeding it
means the name was unresolvable by consensus anyway. Loud refusal stays
for the required path, where a missing scope changes the verdict itself.

## 32. A landing that does not write the method destroys the provenance

On 2026-09-17 the score-zero batch landing matched 14 upstream-harvest v4
bodies and recorded them with method-less notes ("score-zero oracle landing
..."). `match_provenance.py` had nothing to match, so it fell back to stale
evidence: 8 records carried permuter history (`iterations > 0` is hard
permuter evidence) and 6 had no keyword at all. The living docs then reported
permuter 26 / unknown 72 instead of 18 / 66, and the error looked like a
classifier defect. It was not: the evidence was never written.

Two compounding defects in `automation/transplant.py`:

1. `land_score_zero_batches` never reports to the queue at all; reporting is
   a manual follow-up, so provenance depends on whatever prose the operator
   happens to write.
2. `_report_score_zero_match` (the single-mode path) wrote receipt and source
   but no METHOD, although every published stable candidate carries
   `method : METHOD=X` in its header.

The fix propagates the header METHOD into every landing note (explicit
`method=unrecorded` when the header lacks one, never silent), echoes
`method=` on batch RESULT lines for the manual follow-up, and pins all three
in the self-test. Upstream-harvest outranks everything in `_PRECEDENCE` by
design, so registering the method corrects attribution without disturbing
genuine permuter or model evidence, which stays on as contributors.

Rule, matching the classifier's own comment: register the method WITH the
method. Any path that lands a body must write the METHOD marker in the same
step; a follow-up human pass over hundreds of records is not a backstop, it
is how 14 correct landings became 14 wrong attributions.

## 33. One C variable can be two values in the retail binary

`func_us_80194D3C` (BO7 Cerberus) was byte-equal everywhere except the step-3
arena block, and that block differed only in register allocation: retail held
the player address in `$s0`, the candidate held it in `$s3` with `posX` in
`$s0`. About a dozen variants of declaration order, scope, and splitting the
tail into its own `posX` were measured. Every one was equal or worse, and the
tail split broke the function outright.

The defect was not ordering. Retail uses one variable for two values. It
materialises `&g_Entities` once at 0x14F68 into `$s0`, then keeps that same
register for the `AllocEntity` results in three later steps. Reading that as
"the compiler reused a register" is the wrong inference: the compiler reused a
variable, because the source had one.

    entity = &PLAYER;          /* step 3 */
    ...
    entity = AllocEntity(...); /* steps 5, 6, 8 */

That gives one allocno spanning most of the function, with enough references
to outrank `posX`. A dedicated `Entity* player` local is a second allocno with
2 references and a 54-instruction live range, which ranks last, so `posX`
takes `$s0` and the player address is demoted to `$s3`.

The tell is a callee-saved register that holds two logically unrelated
pointers across distant basic blocks. Before churning declaration order, check
whether retail is reusing the variable, and look for the idiom already matched
elsewhere in the tree: `src/boss/rbo3/rbo3.c` `func_us_80192B38` does
`entity = &PLAYER; x = entity->posX.i.hi + g_Tilemap.scrollX.i.hi;`.

Two process notes from the same record:

- A claimed "retail allocator dump" was a candidate's own `-dg` output,
  mislabelled. It reproduced the recorded retail list exactly because it was
  the same file. A dump is only retail evidence if it came from retail source,
  which for a stub cannot exist. The priority model built on it was void, and
  the "impossible priority model" worry it created cost real time.
- Add the explanatory comment after the match is proven, not before. Comments
  cannot move codegen, so there is no reason to leave the odd-looking line
  unexplained in the landed source.

## 34. A static header table shifts every function in the overlay

Shimming `src/st/rnz1/e_spikes.c` from the shared `src/st/e_spikes.h` produced
a build that compiled and linked but was wrong by exactly twelve bytes: every
function from the first one onward sat 0xC higher than retail, and every
branch, `jal` and `lui`/`addiu` pair differed by that constant. The first
per-symbol `asm_diff` blamed `EntitySpikesDamage`, whose element mask was also
wrong, which made the size change look like a code-generation problem in the
wrong function.

The twelve bytes were the header's `static u8 parts_params[][3]` table. A
`static` definition in a header is emitted once per translation unit, into that
object's `.rodata`, and this overlay's link order places the object's rodata
before its text. Retail keeps the same twelve bytes at `D_us_801810A0` in a
separate data segment, so the local copy is both redundant and
layout-changing. `nm -S build/us/strnz1.elf` made it obvious once asked:

    80180db4 0000000c t parts_params      <- new local copy
    801810ac 0000000c T D_us_801810A0     <- retail table, also shifted

The fix is to guard the definition and alias the retail symbol:

    #define SPIKES_PARTS_PARAMS_EXTERN
    extern u8 D_us_801810A0[][3];
    #define parts_params D_us_801810A0

Three habits follow.

- When every symbol in an overlay is off by the same constant, suspect a data
  emission in the object, not an instruction-selection difference. Compare
  function start addresses with `nm -S` before reading any diff.
- `diff.py` infers a function's end from the next symbol in the map. Once an
  earlier function changes size, the diff runs into the following function and
  reports its instructions as the current function's. Bound every comparison
  explicitly, and treat a mismatch whose address is past the function's known
  end as a different function.
- A header shared by several overlays cannot assume its static data belongs to
  the translation unit. If the retail overlay names the table in its data
  segment, the header needs a guard for that case.

The same failure has a second form that does not look like data at all. Shimmed
`src/boss/rbo6/prim_helpers.c` from `src/st/prim_helpers.h` with two functions
whose bodies were already correct, and the overlay was again uniformly wrong,
this time by 8: retail `prim_helpers` text starts at `0x801B0538` and ours at
`0x801B0540`, and `PrimDecreaseBrightness` was instruction-identical to retail
apart from the shift. The 8 bytes were a local initializer,
`SVECTOR rot = {0, 0, 0};` inside `UnkPrimHelper`. Retail does not build that
vector on the stack; it loads 8 zero bytes from `D_us_8019D0AC`, a constant
`unk_30D68`'s rodata blob already owns. The literal made the compiler emit a
second copy into `prim_helpers`' own `.rodata`, and this overlay's link order
places rodata before text, so everything after it moved.

A literal initializer in a shared body carries exactly the same risk as a named
static table, and the same guard shape fixes it:

    #ifndef PRIM_HELPER_ROT_INIT
    #define PRIM_HELPER_ROT_INIT {0, 0, 0}
    #endif

    extern SVECTOR D_us_8019D0AC;
    #define PRIM_HELPER_ROT_INIT D_us_8019D0AC

The general rule is narrower than "do not use literals". A constant costs the
overlay nothing when retail also had to materialise it locally, which is the
common case and why most shims land unchanged. It costs 8 or 12 bytes of shift
when retail folded the same value into a neighbouring translation unit, and the
only way to know which happened is to check the retail instruction that loads
it: a `lui`/`addiu` pair naming a symbol means the constant is shared and the
header must alias it, while a `%hi`/`%lo` of the function's own rodata or a
stack store means a local copy is correct.

## 35. The retail data symbol may be the base of a split struct array

Shimming `src/st/rnz1/e_medusa_head.c` reproduced lesson 34 exactly: the
header's three static tables added 0x78 bytes, `EntityMedusaHeadSpawner` moved
from `0x3AF90` to `0x3B008`, and its table reference moved from `0x80181F34` to
`0x80181CA4`. RNZ1 has no `.data` subsegment for this translation unit at all;
`config/splat.us.strnz1.yaml` lists only the generic `[0x1E68, data]` blob, and
`asm/us/st/rnz1/data/1E68.data.s` is the live owner of the retail tables.

What made this one look harder than the spike shim is that retail does not name
the spawn parameters as an array. It references three separate symbols:

    lw   $v0, %lo(D_us_80181F9C)   velocityX of entry 0
    lhu  $a1, %lo(D_us_80181FA0)   posX of entry 0
    lhu  $a1, %lo(D_us_80181FA2)   facingLeft of entry 0

Those are the first entry's fields, split into their own symbols, and entry 1 is
reached by adding `side * 8` to the base. The header's C indexes a single
`MedusaHeadInitParams medusaHeadInitParams[]`, so aliasing the base alone
reproduces the addressing:

    #define MEDUSA_HEAD_DATA_EXTERN
    #define medusaHeadSpawnerParams D_us_80181F34
    #define anim_medusa_head        D_us_80181F94
    #define medusaHeadInitParams    D_us_80181F9C

Reproducing the split symbol names is not required, and inventing separate
scalars for them would break the array indexing. The rule: alias the lowest
address retail uses for the object and let the C field offsets do the work. A
split symbol only needs its own alias when a function loads it directly instead
of through a base plus index.

The same TU then showed a second, unrelated difference. `asm_diff` with equal
sizes is essential here: while the data shift was still present the diff was
misaligned by 0x78 and reported the tail of `EntityMedusaHeadBlue` as a
structural rewrite. Once the alias fixed the addresses, the only remaining
change was two statements that RNZ1 executes after the forward stages' position
and side logic:

    self->posY.i.hi = (Random() & 0x7F) + 0x40;
    side = Random() & 1;

Both are guarded in the shared header, which keeps the other four overlays
untouched. The important detail is what stays in front of them: the forward
stages' `rand() & 3` branch still runs in RNZ1 even though its result is
immediately overwritten, because `rand()` advances the RNG stream and the retail
code therefore still calls it. A dead-store pass would delete the branch and
change every later random value in the stage. Returning to the retail assembly
for the branch shape, rather than trusting the C to look tidy, is the difference
between a match and a checksum that fails in a different function.

## 36. An extern alias must copy the declaration's shape, not just its address

RNO2's background house needed the same `..._DATA_EXTERN` treatment as RNZ1's
medusa head. `config/splat.us.strno2.yaml` has no `.data, e_background_house`
subsegment; the vertex pointers, index arrays and both tables live in the
generic `[0xA64, data]` blob, so a bare include would append their bytes and
shift every later data, rodata and text symbol in the overlay. The extern
branch was written and the first build was still five bytes short.

Two independent mistakes, and the first is the one worth remembering.

`D_us_80180C48` labels the array of nineteen vertex pointers. I declared it as
if it were one pointer:

    extern SVECTOR* D_us_80180C48;       /* wrong: one indirection too few */

Every use of `vertices` then loaded the array's first element and treated that
vertex as the table base. The two codepaths look deceptively similar:

    target:  lui s6,%hi(D_us_80180C48); addiu s6,s6,%lo(D_us_80180C48)
             lw  a0,0(s6)
    ours:    lui s2,0x8018; lw s2,0xc48(s2)
             lw  a0,0(s2)

Both end in `lw a0,0(...)`, so a quick read of the C suggests the same shape.
They do not touch the same address: the target reads the array base, ours reads
the first entry. The fix is to repeat the original declaration's indirection
count:

    extern SVECTOR* D_us_80180C48[];     /* array of vertex pointers */

which decays to exactly the address retail's `la` produces. An alias has to
mirror the shape of the object it replaces; matching the address alone is not
the contract.

The second difference was behavioural. RNO2 rotates the whole house by 0x800 in
Z, half a turn in the PSX 12-bit angle units, where NO2 and DRE use 0. Retail
emits `ori v0,zero,0x800` and `sh v0,0x24(sp)` between the `rot.vy` load and
the `RotMatrix` call. In the C that is only a `rot.vz` assignment, so nothing
about the shared body hints at the divergence; it is now the guarded
`BACKGROUND_HOUSE_ROT_Z` parameter. RNO2 also passes 0x30 to `SetGeomOffset`
and subtracts 0x30 from `posY` where the defaults use 0xC0
(`BACKGROUND_HOUSE_GEOM_Y`), and its entity enum is `E3D_BACKGROUND_HOUSE`
without the underscore `E_ID()` inserts (`BACKGROUND_HOUSE_ENTITY_ID`).

The diagnostic worth keeping is the prologue. The target saved nine
callee-saved registers, ours eight, and the target's `self` sat one register
away from ours. A one-register prologue difference is usually a value-model
difference, not a scheduling difference: here the wrong pointer type had
removed one live value from the loop. Read the saved-register set before
reading the diff body.

## 37. A compiler switch table is always 8-aligned, and a switch-case include can hide a break

RNO2's `EntityPrisoner` was instruction-identical to retail in the first alias
build and still failed the checksum. The body, the case order, the register
allocation and every branch target matched. The difference was four bytes of
padding.

Retail's RNO2 rodata starts at `0x801B1C54`, which is 4 mod 8. The debug format
string `D_us_801B1C90` is 16 bytes and ends exactly at `0x801B1CA0`, and retail's
17-entry dispatch table starts there, four-byte aligned, not eight.
`cc1-psx-26` emits a C switch table after an eight-byte alignment directive, so
the compiler table lands at `0x801B1CA4`. That inserts four bytes before the
first table and, because the table is 0x44 bytes, another four before the sealed
door's table at `0x801B1CE4`, which then lands at `0x801B1CE8`. Every later
rodata and text symbol shifts by 8. The overlay was 8 bytes longer,
`EntitySealedDoor` and `strno2_TEXT_START` moved by 8, and `EntityPrisoner`
itself disassembled identically. Nothing inside the function pointed at the
cause.

`asm_diff` is not a reliable detector for this. The first run showed a single
one-sided `j` row and stopped, which reads like a scheduling difference at the
case 6 tail. The real evidence was the built ELF symbol table:
`D_us_801B1C90` at `0x801B1C90` but `jtbl_us_801B1CE4` at `0x801B1CEC`, eight
bytes late, with the object's `.rodata` showing `jtbl.4` at offset 0x4C instead
of 0x50.

The fix is the lesson-22 chassis, one level more explicit.
`static void* const jtbl[] ALIGNED4 = { &&case_0, ... };` with `ALIGNED4`
(`__attribute__((aligned(4)))`) lands the table at the retail address even
though the compiler's own table would not, and `goto *jtbl[step];` after a
`step >= 0x11` bounds check produces the retail `sltiu`/`beqz`/`sll`/`lw`/
`jr` dispatch. The case bodies are unchanged; only the labels and the exit got
macros. The splat three-TU split is the fallback, and it costs two new files and
a build-rule regeneration for the same bytes.

The second trap is the one worth generalising. `src/st/pad2_anim_debug.h` is not
a function. It is a fragment pasted into a `case`, and its two guards end in a
bare `break` that leaves the enclosing switch. Under a computed goto there is no
switch, so those `break` statements become invalid and the build fails. Wrapping
the include in `do { ... } while (0)` gives them the same destination the switch
gave them, and the loop runs once because the condition is false. Any shared
switch-case fragment reused under a jump table needs that wrapper, because
`break` is bound to the nearest loop or switch at the point of expansion, not to
the construct it was written for.

Two rules follow. A table that matches retail's values can still land at the
wrong address, and the symbol table, not the function diff, is what shows it. A
shared body that compiles in one consumer can be structurally invalid in another
even when the bytes around it look right.

## 38. A body moved between overlays loses the declarations it inherited

RNO2's sealed door is the NO2 variant, not the blue-door body that NO0, NZ0,
DAI and RNZ0 share. Retail says so plainly: three primitives instead of five,
`PlaySfxVolPan` instead of `PlaySfx`, `tpage` 0x1F, CLUT 0x198, six UV rows and
four tile rows, and no jewel-of-open message box. Diffing the 869 retail
instructions against the green NO2 overlay produced six rows: five `%lo`
addresses and one immediate, `li v0,0x21B` against `li v0,0x200`. So the body
could move as it stood, and only the alternate-door CLUT needed to be a
parameter.

The move follows the pattern this tree keeps reusing. The body and its helper
go into `src/st/e_sealed_door_no2.h`; `src/st/no2/e_sealed_door.c` becomes an
include with `SEALED_DOOR_CLUT 0x198`; `src/st/rno2/unk_3459C.c` includes the
same header with `SEALED_DOOR_DATA_EXTERN` and `SEALED_DOOR_ALT_CLUT 0x200`.
NO2 stayed green through every iteration, which is the cross-check that the
extraction itself changed nothing.

Two traps, and the first is not in the body at all.

An overlay header supplies declarations that the body uses and never mentions.
`src/st/no2/e_sealed_door.c` opened with `#include "no2.h"`, and that is where
`g_EInitCommon` came from. The shared header did not declare it, RNO2's include
chain does not either, and `cc1-psx-26` at `-w` compiled the undeclared name as
zero with no diagnostic, the trap `docs/STYLE.md` warns about. Retail emits

    lui   a0,0x8018
    addiu a0,a0,0x874          /* NO2 */
    addiu a0,a0,0x8A4          /* RNO2 */

and the build emitted `move a0,zero`, two instructions and eight bytes short,
with `InitializeEntity` receiving a null init table. The body was 0xD8C against
0xD94. `asm_diff` does not name the cause; what localized it was the built
symbol table, where `EntitySealedDoor` was eight bytes short while
`SealedDoorIsNearPlayer` sat correctly at `0x801B5EE4`. The fix is one line:

    extern EInit g_EInitCommon;

A body lifted out of a translation unit has to carry every declaration it used
to inherit. The only way to find the ones that were missed is to compare the
built size against the retail range before trusting an instruction diff.

The second trap refines lesson 36. The two tables live in the D58 blob, so the
header aliases them instead of defining them. The first alias was wrong in a
way that still compiled to the correct size:

    extern u8 D_us_80180EB8[];
    #define g_eBlueDoorUV ((u8(*)[8])D_us_80180EB8)

A cast to a pointer-to-array is not the same expression as an array. Inside
each loop GCC folded the row offset into a freshly materialized base instead of
reusing one base with a displacement, and the second loop then materialized its
own base, `0xEF0`, rather than reusing `a2` with an eight-byte displacement:

    cast:   lui   t0,0x8018
            addiu t0,t0,0xEE8
            sll   a2,a0,0x4
            addu  a0,a2,t0
            lhu   a0,0(a0)
            ...
            lui   t0,0x8018
            addiu t0,t0,0xEF0
            ...
            lhu   a0,0(a0)

    array:  lui   v1,0x8018
            addiu v1,v1,0xEE8
            sll   v0,a0,0x4
            addu  a2,v0,v1
            lhu   a0,0(a2)
            ...
            lhu   a0,8(a2)

Declaring the arrays with their full type

    extern u8  D_us_80180EB8[][8];
    extern s16 D_us_80180EE8[][8];

restores base-plus-displacement addressing. Lesson 36 said an alias must copy
the declaration's indirection count; this adds that it must copy the whole
type. A cast reproduces the address and loses the codegen.

Then the switch table, which needed no work at all. Retail's sealed-door table
is at `0x801B1CE4`, offset 0x90 from the `unk_3459C` rodata subsegment start.
That offset is eight-byte aligned, and `cc1-psx-26` aligns its tables to eight
bytes relative to the section start, so the compiler's own table landed on the
retail address. This is the other half of lesson 37: the prisoner's table sat
at offset 0x4C and had to be forced with `ALIGNED4`, while this one sat at 0x90
and did not. The rule is section-relative, so compute the offset before
reaching for a computed goto.

Result: `EntitySealedDoor` at 0x801B5F5C size 0xD94,
`SealedDoorIsNearPlayer` at 0x801B5EE4 size 0x78, the tables at 0x80180EB8 and
0x80180EE8, and `RNO2.BIN` byte-identical to retail.

## 39. A mirrored twin shares the tables and still differs at four opcodes

The RNO2 secret-wall particle updater `func_us_801AB9EC_from_bo0` is NO2's
`func_us_801B59C4` with the room mirrored. The two bodies have the same
control flow, the same table shapes and, for the velocity table, the same
bytes. Four instructions separate them, and each one changes behaviour that a
straight twin copy would get wrong.

**1. Case 0 loads the destination before the table word.** Retail RNO2
subtracts:

    lw   v1,0xC(a0)      ; prim->next->u0
    ...
    lw   v0,%lo(D_us_80180D58)(at)
    nop
    subu v1,v1,v0
    sw   v1,0xC(a0)

NO2 stores the table word directly. Both tables begin with `0xFFFF8000`, so
the C reads like a negation in either overlay. In NO2 `u0` becomes -0x8000; in
RNO2 it becomes `old + 0x8000`, preserving the horizontal speed the spawner
left on the primitive. The load order is the tell: loading the destination
before the table value means a compound assignment, not an assignment.

**2. Cases 1 and 4 add a floor bound.** RNO2 tests

    if ((collider.effects & EFFECT_SOLID) || posY > 0x100)

where NO2 tests only the collision flags. RNO2 throws its debris down and off
the bottom of the room, where `CheckCollision` reports no solid, so the row
bound is the real impact condition. Without it the fragments fall forever and
the `E_INTENSE_EXPLOSION` spawn never runs.

**3. Case 2 keeps the horizontal term positive.** RNO2 stores
`(Random() & 7) * 0x2800`; NO2 negates it. The missing `negu` is the mirrored
direction. Nothing in the data says which way is intended; the mask and
multiply are identical.

**4. Case 3 flips the start value and the tile test together.** RNO2 stores
`-0xE000 - ((Random() & 7) << 0xE)` where NO2 stores `0xE000 - ...`, and the
selector inverts with it:

    if (LOW(prim->next->u0) < 0) {
        prim->next->r3 = 16;
    } else {
        prim->next->r3 = 17;
    }

That compiles to `bgez` with `0x11` in the delay slot and `0x10` on the
negative path. NO2's `> 0` form picks 16 for the positive half. The sign of
the velocity and the polarity of the test are one decision; changing either
alone leaves a legal body drawing the wrong sprite half.

The data labels are their own trap. The 16-row fixed-point table is published
as two labels four bytes apart, `D_us_80180D58` on row 0 column 0 and
`D_us_80180D5C` on row 0 column 1. That is spimdisasm naming the nearest label
at each first access, not two arrays. Declaring

    extern s32 D_us_80180D58[][2];

makes the second column `%lo + 4`, which the linker resolves to
`D_us_80180D5C`; both labels stay defined by `D58.data.s`, and this translation
unit emits no data of its own. Two separate one-dimensional arrays would also
link, but they give the compiler two independent bases and lose the shared
`sll r3,3` address arithmetic. The declaration has to describe the logical
object even when retail splits its labels, which is lesson 36 at label
granularity. The tpage table is `extern s16 D_us_80180DD8[]` because retail
indexes it with `r3 << 1`; declaring it `u8[]` compiles without a diagnostic and
addresses half the bytes.

Result: all four remaining stubs in `src/st/rno2/unk_3459C.c` now have C
bodies, `func_us_801AB9EC_from_bo0` at 0x801B459C size 0x618, and `RNO2.BIN`
byte-identical to retail.

## 40. Same address, same bytes, different source: the enemy-def access form sets the schedule

`g_api` is at 0x8003C774 and its `enemyDefs` member is at 0x8003C808.
`g_api_enemyDefs` is declared at that same address, so `g_api.enemyDefs[N]` and
`g_api_enemyDefs[N]` name the same memory at runtime. They are not the same
compile. In the unlinked object the first is `lui v0; lw v0,0x94(v0)` and the
second is `lui v0; lw v0,0(v0)`; after relocation both become
`lui v0,0x8004; lw v0,-0x37F8(v0)`. The linked checksum cannot tell them apart,
and the object size can even agree, because the dot form's extra `lw` is
exactly the size of the `nop` the underscore form drops.

The RNO2 flying zombie needs the dot form at every hit-point site. Retail's
prologue is:

    sh   zero,0x3c(s1)     # hitboxState = 0
    lui  v0,0x8004
    lw   v0,-0x37f8(v0)
    nop
    lhu  v0,0x25c(v0)

The two-load chain pins the pointer load after the store and leaves the delay
slot unfilled, which is the retail `nop`. The single-load forms,
`g_api_enemyDefs[N]` or a local `EnemyDef*` assigned from it, let GCC hoist the
address computation above the store and put the store in the delay slot,
losing four bytes per block. `EntityFlyingZombie2` has two such blocks, hence
the 8-byte shortfall at 0x824 against retail 0x82C. `EntityFlyingZombie1` also
flips register allocation: the dot form gives retail's `lhu a0` result and
`v1` step counter, while the local-pointer form gives `lhu v1` and puts the
base in `a0`.

Two measurement traps sat on top of this. `asm_diff` shells out to make and
prints `make: Nothing to be done for 'build/us/RNO2.BIN'` when the object
changed but the binary did not; the diff then describes the previous build.
Force `ninja build/us/RNO2.BIN` after any edit before trusting it. And a size
sweep is not an oracle: the dot form's 0x82C was right for the wrong reason
until the expected object's `.text` showed `lw 0(v0)`, not `lw 0x94(v0)`. The
expected object is the ground truth for the unlinked encoding; the linked
binary is the ground truth for the final bytes, and both have to agree.

Result: both RNO2 flying-zombie records matched, 0x82C and 0x5FC, `RNO2.BIN`
unchanged at 313816 bytes.

## 41. RNO2's house shader is not the NO2 body, and expected/ is not a source oracle

`func_us_801B4DA4_from_bo0` is upstream's `EntityHouseShader`
(`src/st/rno2/e_house_shader.c`), not the `src/st/no2_unk_34DA4.h` body that
the other RNO2 stubs reuse. Three translucent quads carry RNO2 constants:
quad 5 uses `r0/g0/b0 = 0x48/0x30/0x48`, quad 6 uses
`u0=u2=0x49, u1=u3=0x71, v0=v1=0x97, v2=v3=0xBF`, and quad 7 uses
`x0=x2=0x39, x1=x3=0x81, y0=y1=0x87, y2=y3=0xCF`. Everything else is the NO2
body. Parameterising the shared header for those three rows would be more work
than a standalone translation unit, and the header has to stay byte-identical
for NO2 and BO0.

The clip rectangle is not a local aggregate. Retail copies it from
`D_us_801B1C4C`, the first eight bytes of `e_spikes`'s rodata segment, so the
TU declares `extern RECT D_us_801B1C4C;` and `e_spikes.c` keeps ownership
through `INCLUDE_RODATA`. A local `RECT rect = {0, 0x100, 0x50, 0xC0};`
compiles to the same instructions but emits eight bytes of rodata here and
shifts every later RNO2 symbol.

The instruction-level trap is the allocator spelling. `g_api` is at
0x8003C774; the prim and env pointers are fields at +0x6C and +0x88, and splat
also publishes labels at 0x8003C7E0 and 0x8003C7FC named
`g_api_func_800EDB58` and `g_api_func_800EDB08`. The dot form emits
`lui v0,%hi(g_api); lw v0,0x6c(v0)`, the alias form emits
`lui v0,%hi(g_api_func_800EDB58); lw v0,0(v0)`. Raw
`objcopy --only-section=.text` against `expected/` therefore shows three
differing bytes, the `%lo` immediates of the three allocator loads (one prim,
two env). They are a relocation display artifact: both spellings resolve to
the same linked address, and `asm-diff` prints the same
`lw v0,-0x3820(v0)` and `lw v0,-0x3804(v0)` on both sides.

Do not "fix" that object diff with the alias spelling. The alias form is one
instruction shorter, 0x50C against 0x510, and changes the allocation: the
pointer goes to `a1`, `move a0,s0` is hoisted above the flags store to fill the
load delay, and the flags store lands in the `jalr` delay slot. Retail's 0x510
schedule needs the pointer in `v0`, which forces the flags store first, leaves
a real `nop` in the load delay, and puts `move a0,s0` in the `jalr` delay slot.
The four missing bytes shift every later overlay symbol and break the checksum.

The general rule is lesson 40's, with the direction reversed: when two
spellings name the same address, the linked artifact and the resolved
disassembly decide which one is source truth. `expected/*.o` is reassembled
retail assembly, so its relocation names are splat's nearest-label choice, not
a record of the identifier the original source used. Judge this TU by
`RNO2.BIN`, not by `cmp` on the object.

## 42. RNO2 has upstream bodies, but the fork's data layout splits them

`EntityBreakable` and `EntityBreakableDebris` are upstream's
`src/st/rno2/e_breakable.c`, not the shared `src/st/e_breakable_with_debris.h`
body. Two RNO2 behaviours make them distinct: breakable type 0, the wall-double
candelabra, sets `drawFlags = ENTITY_ROTATE` and `rotate = ROT(180)` on init and
resets both when it breaks, and the bust takes the persistent item drop and
`DestroyEntity` path (the `STAGE_IS_TOP` branch in the shared header) instead of
falling through to `ReplaceBreakableWithItemDrop`.

The porting seam is data, not code. Upstream defines ten static tables in the
same translation unit, but this fork's splat config puts them in the shared data
blob at 0x80180A64 and gives `unk_322E4` only the 0x28-byte jump table at
0x31C24. Copying upstream's statics would move every later symbol, so the body
references the blob through extern aliases and the compiler emits only the jump
table. The same pattern already landed the flying zombies and the secret wall.

RNO2 is an inverted stage and upstream says so in `rno2.h`. Our fork had omitted
`#define INVERTED_STAGE`, so the shared header's inverted branches would have
compiled the wrong direction. Adding it is safe now because none of the shared
headers included by the other RNO2 translation units test that macro; all 30
RNO2 objects were rebuilt and the overlay stayed byte-identical. The two palette
values the debris body needs, `PAL_BREAKABLE` 0x226 and `PAL_BREAKABLE_DEBRIS`
0x22A, were missing from the same header and are now there.

The proof for this pair is the whole overlay, not an object diff: after the two
bodies replaced their `INCLUDE_ASM` lines, `RNO2.BIN` still hashed to
`e92dc877e03e4785414a72bf1b3603345eade364` at 313816 bytes.
