# Register hazards: what blocks leaner translated code here

Written 2026-12-25 for story 3.1 and 3.2 of `backport-case-zero-forward.md`, as research only.

**Since then (same day, `imported-fixes.md` §26):** the detector is in `tools/`, it knows the two
rules below, the accepted list exists, and `skip_msr` is on. Every other option is still off, and
the tripwires are not written yet.

XenonRecomp can keep guest registers in C++ locals instead of the shared `PPCContext`. A local
belongs to one function and starts at zero. Code that expects a register from another function then
reads a wrong value and says nothing. This document checks every place the census flagged.

## Summary

- **The two "new" hazard classes are false alarms.** H2 (CTR read after a call) and H3 (`mfmsr` used
  as a value) contain no real hazard. Case Zero's detector stops at a call without looking at what the
  call does. Ours looks now.
- **H1 is 7 functions now, not 8.** The eighth was the tail of memset, which commit `1cbab76` put back
  into memset. The other 7 match Case Zero's 7 one for one, and nothing in the image reaches them.
- **`ctr_as_local` and `skip_msr` do not need to stay off** for the reasons the plan first gave. Neither
  needs a sync entry. `skip_msr` needed only the corrected detector, and is on. `ctr_as_local` also
  needs three host files changed and the 7 tripwires.
- **`skip_lr` needs a list of four targets.** This is the option that can fail silently: a target
  missing from the list compiles and then misbehaves.
- **`non_argument_as_local` and `non_volatile_as_local` are the ones with real hazards.** They need a
  generated sync list (240 functions today) and a review that this document did not finish.

Labels used below: *measured* means read from the image, the generated code or a run of a tool;
*inferred* means a conclusion about meaning.

## Verdicts

| class | function | flagged for | verdict |
|---|---|---|---|
| H2 | `sub_825D4EC0` | `bdnz` after a call | False alarm. The callee never touches CTR |
| H2 | `sub_825D5188` | `bdnz` after a call | False alarm. Same callee |
| H3 | `sub_829D5C98`, two reads | `r3` after `mfmsr r3` | False alarm. `r3` is a timer result by then |
| H1 | `sub_821CB198` | cr6 at entry | Unreachable duplicate, inside `sub_821CB108` |
| H1 | `sub_827718E0` | cr6 at entry | Unreachable duplicate, inside `sub_827717F8` |
| H1 | `sub_8282E908`, `sub_8282E91C` | CTR at entry | Unreachable duplicates, inside memcpy `sub_8282E8F8` |
| H1 | `sub_8282EC50`, `sub_8282EC5C` | CTR at entry | Unreachable duplicates, inside memset `sub_8282EC40` |
| H1 | `sub_829979F0` | all CR fields | Unreferenced setjmp |

The plan counts "H3: 2" as two functions. It is **one function with two flagged reads**.

## How it was measured

- Generated code: made again from `config/CaseWest.toml` at `dcff452` with every option off. It is
  identical to the `ppc/` in use. Two more trees were made with options on, all in an ignored folder.
- Detector: Case Zero's `tools/find_local_register_hazards.py` at `5afe659`. Its self-test passes here:
  17 of 17 known cases, and 100 of 100 save ladders that must be flagged are flagged. Census:
  58,445 functions, H1 7, H2 2, H3 2 reads out of 268 `mfmsr` sites, `xer.so` never written.
- Its H3 check had no known-answer case, so H3 was checked a second time by a separate walk over the
  raw instructions, with one control that must hit and one that must not. Both controls passed. Our copy
  now has 12 such cases of its own.
- Guest code was read with `tools/gdis.py`. It prints VMX128 instructions as `.byte`.

## H2: the two CTR loops

Both functions have the same loop. CTR is set once, to 4, just before it:

```
825D4F80  mtctr  r10                 ; r10 = 4
825D4F94  lwz    r10, 0x10(r28)      ; loop head
   ...    (one path only)  bl 0x82833530
825D5150  bdnz   0x825d4f94
```

In `sub_825D5188` the `mtctr` is at `825D5260` and the loop head at `825D527C`. The path that skips
the loop never reaches the `bdnz`.

The only call in either loop is `sub_82833530`. This is the whole function:

```
82833530  cntlzd r5, r3
82833534  sld    r3, r3, r5
82833538  cmpdi  r3, 0
8283353C  beq    0x8283354c
82833540  subfic r5, r5, 0x43e
82833544  rldicl r3, r3, 0x35, 0xc
82833548  rldimi r3, r5, 0x34, 1
8283354C  std    r3, -8(r1)
82833550  lfd    f1, -8(r1)
82833554  blr
```

It converts an unsigned 64-bit integer to a double. It calls nothing and has two paths. **Neither
writes CTR, so it preserves CTR on every path.** The compiler knew that and kept the loop count live
across the call. The value belongs to the caller from start to end, which is exactly what a local gives.

**Run check.** Both functions, the callee and their save ladders were compiled alone, once from the
options-off code and once with CTR, CR, XER, the reservation and MSR as locals. 200,000 random inputs,
92,582 of them through the call: the output hash is the same. With a callee changed on purpose to
write CTR, the options-off hash changes, so the test can see the problem it looks for.

**What the functions do** (*inferred*): they build conversion constants for a pixel format. For each of
four channels they read a mask and a shift, work out the width in bits, and write vectors of masks,
scales and offsets that depend on the channel type. `sub_825D5940`, a surface conversion routine, is
the only caller of both. One serves the reading side and the other the writing side; which is which
was not established. Case Zero has no shape match for them.

## H3: the Bink function

`sub_829D5C98` contains four copies of the same atomic add:

```
829D5E48  mfmsr   r3                 ; save the interrupt state
829D5E4C  mtmsrd  r13, 1             ; interrupts off
829D5E50  lwarx   r5, 0, r6
829D5E54  add     r4, r29, r5
829D5E58  stwcx.  r4, 0, r6
829D5E5C  mtmsrd  r3, 1              ; restore
829D5E60  bne     0x829d5e48
```

The compiler picked `r3` for the saved state in this copy. The two flagged reads are later:

```
829D5EFC  bl      0x829d0b10         829D5FB8  bl      0x829d0b10
829D5F00  lwz     r11, 0x8c(r31)     829D5FBC  lwz     r10, 0x34(r31)
829D5F04  mr      r30, r3            829D5FC0  subf    r11, r23, r3
```

`r3` here is what `sub_829D0B10` returned. That function reads a millisecond counter and returns it; it
does not read `r3` on entry (it first calls a function that overwrites `r3`). There is a third read
at `829D5F9C`, also right after a call to the same timer.

**Used for:** elapsed time added to two counters at offsets `0x30` and `0x34`. **What the host must return for
`mfmsr`: nothing in particular.** The value is only handed back to `mtmsrd`. What must be right is the
timer, and no option touches that.

**The function** (*inferred* from the arguments and from the setup code at `829D65AC`, which stores its
address in a table of file callbacks): Bink's "read a frame from the file" callback. It seeks if needed,
copies what is already buffered, reads the rest from the file and records the time spent.

**The whole image** (*measured*): all 268 `mfmsr` sites are `mfmsr rA; mtmsrd r13,1; lwarx/ldarx`. All 582
`mtmsrd` sites write either `r13` or a saved state. No site reads the saved value for anything else
before a call or a rewrite. The host never reads `ctx.msr`. With `skip_msr` on, the generated code has
no use of `ctx.msr` left (850 with it off).

**Could a call receive the saved value as an argument?** The detector now follows every direct call:
no function reads the register before writing it. It cannot follow a kernel import (59 paths) or an
indirect call (67 paths). The imports reached that way take fewer arguments than the register's
number. The indirect calls were not read one by one. The value there is a leftover from
the atomic loop: with the option off, the made-up interrupt state every thread starts with.

## H1: the seven unreachable entries

Case Zero accepted its entries because no direct caller, no data word and no address-building
instruction pair names them. The same three searches were repeated here on this image:

| Case West | Case Zero | only branch to it in the image | that branch is |
|---|---|---|---|
| `sub_821CB198` | `821C75C8` | `821CB134` | inside its own parent |
| `sub_827718E0` | `827D5BF4` | `82772CC8` | the parent's loop |
| `sub_8282E908` | `8280FDE8` | `8282E920` | memcpy's loop |
| `sub_8282E91C` | `8280FDFC` | `8282E904` | memcpy's start |
| `sub_8282EC50` | `82810280` | `8282EC60` | memset's loop |
| `sub_8282EC5C` | `8281028C` | `8282EC4C` | memset's start |
| `sub_829979F0` | `82991EA0` | none | |

- Data words, address pairs and switch labels: none for all seven. The searches find known cases: the
  address of `sub_829D5C98` as a pair, the thread entry `sub_8276FAC8` as a pair, and
  `sub_8246D1A0` as a data word.
- In the generated code the first six run as labels inside their parent. As separate functions they
  are called only by another entry of the same loop (`sub_8282E908` from `sub_8282E91C`, for example),
  which nobody calls.
- The first six exist only because `config/CaseWest.toml` lists them as function starts.
- `sub_821CB108`, memcpy, memset and setjmp are unique 1.000 shape matches of Case Zero's.
  `sub_827717F8` does not match by shape, because the compiler chose other registers (`r4` where Case Zero
  has `r6`). It was compared by eye: same frame, same `0xff` test, same jump table size.
- `sub_829979F0` is setjmp. Its partner longjmp, `sub_829976D0`, is not referenced either.

**Case Zero's reasoning applies to all seven.** They are accepted in
`config/local_register_accepted.txt`, and each still needs a tripwire before `cr_as_local` or
`ctr_as_local` goes on: the detector fails until then. If one is ever
entered through an address built some other way, the tripwire says so. The eighth plan entry no longer exists
(`0x8282ECD0`), and must not be on the list.

## Who reads the caller's address (LR)

| target | hook | needs this return address | effect if it is wrong |
|---|---|---|---|
| `sub_82792530` | `zombie_heap.cpp:88` | `0x82588994` | The zombie heap block does not grow. **On by default** |
| `sub_82790278` | `zombie_heap.cpp:107` | `0x825889AC` | The heap itself does not grow. **On by default** |
| `sub_8246D1A0` | `camera_fov.cpp:155`, `170` | `0x8246F730` (virtual call) | No field of view change, and wide screens lose their culling fix |
| `0x829CADE4`, `XamGetSystemVersion` | `imports.cpp:3461` | `0x82606798`, `0x82606D5C` | Session calls refuse. Only matters with `CW_XLIVE_COOP=1`; otherwise the answer is 0 for everyone |

All four are confirmed, and the call instructions before those addresses were read in the image. **No
fifth one was found.** Every other read of LR in `runtime/` only prints or labels a log row:
`crash_report.cpp`, `guest_thread.cpp` (wait callers), `rumble_guest.cpp`, `fe_probe.cpp`, and the
remaining lines in `imports.cpp`. `native_kbm.cpp` does not read LR here, unlike in Case Zero.

Two more things break under `skip_lr`, both diagnostics: the guest stack walks in `crash_report.cpp:134`,
`guest_thread.cpp:229` and `KeBugCheck` read return addresses that the guest no longer saves. They must print
"n/a" instead of old values, as Case Zero does with `caller_lr.h`.

In guest code, 6 of 40,720 `mflr`/`mtlr` instructions do not use `r12`. They are in setjmp, longjmp
and `sub_82838F10`, a wrapper around `RtlUnwind`. None uses LR as data on a path that can run.

A trial `caller_lr.toml` with these four targets was generated and passes the `verify_caller_lr.py` gate,
with its address table rewritten for this game: 1,994 direct calls keep LR, 113,213 drop it, 30,468
indirect calls keep it. Adding a fifth target without regenerating makes the gate fail, as it should.

## Host code that touches registers the options move

The 58 files of the runtime that are ours were checked by the compiler alone (no build) against each
generated set. Options off: all pass. This is the complete list of failures on macOS; a text search over
all platforms found no others.

| place | register | with the options | change needed |
|---|---|---|---|
| `imports.cpp:2988`, `MintedExportStub` | CTR | does not compile | Case Zero `4720508`: one stub per slot |
| `debug_tunables_cw.cpp:746-747`, debug menu action | CTR | does not compile | Pass `callback` straight to `PPC_CALL_INDIRECT_FUNC` |
| `crash_report.cpp:201`, `296`, `562` | CTR | does not compile | Print "local, not visible", and drop the null-call guess |
| `crash_report.cpp:361-366`, `396` | r0, r2, r11, r12, r14-r31 | does not compile | Same, only for the last two options |

The plan names the first two and misses `crash_report.cpp`. **These fail loudly**, so none can slip through.
The parked files in `port-pending/` use CTR too, but are not built. No host file reads or writes CR, XER,
the reservation or MSR, and none reads a caller's r14-r31. None of the hooked functions is on the
trial sync list.

## Recommendation per option

| option | verdict | reason |
|---|---|---|
| `cr_as_local` | Safe after the common work | H1 only, 3 unreachable functions |
| `xer_as_local` | Safe after the common work | No hits, and `xer.so` is never written |
| `reserved_as_local` | Safe after the common work | No hits |
| `ctr_as_local` | Safe after the common work, plus the three host files | H2 is a false alarm. No sync entry needed |
| `skip_msr` | **On** | H3 is a false alarm. No host reader. It uses neither the accepted list nor the tripwires |
| `skip_lr` | Safe only with the four named targets | Leave off until the list, the gate and `caller_lr.h` are in |
| `non_argument_as_local`, `non_volatile_as_local` | Leave off for now. Only together, and only with the generated sync list | Real hazards, see below |

**Common work:** a tripwire for each of the 7 functions. The accepted list and the corrected detector
are done.

**The corrected detector.** As imported it failed on H2 and H3 here. These functions are not on the
accepted list: that list means "never runs", and these do run. The tool knows two rules instead:

1. H2: a direct callee that makes no calls and does not write the register preserves it. 0 hits, and
   2 again when the callee is changed to write CTR.
2. H3: a call ends the life of `r0` and `r3` to `r12`, unless a direct callee reads the register before
   writing it. 0 hits, and a hit again when the value is really used.

| groups checked | before the rules | after |
|---|---|---|
| `msr` | 2 | 0 |
| `cr`, `ctr`, `xer`, `reserved`, `msr` | 38 (H1 34, H2 2, H3 2) | 34, all H1 and all accepted |

The self-test has 48 checks: 42 known answers and 6 on this image. It must read a tree from
`tools/gen_ppc_options_off.sh`. A tree made with a checked option already on is refused, because what the
check looks for is no longer in it.

The sync list mechanism does not cover CTR anyway: it handles r, f and v registers only.

**The last two options.** The solver lists 240 functions (the plan's trial said 241, before the function
bounds were repaired), 19 of which also return a value. No value comes from an indirect call. By how
they are reached:

| group | count | state |
|---|---|---|
| Called directly | 89 | The sync entry covers those calls. 3 of them also have their address taken |
| No reference at all | 113 | 62 come from our own config, 43 are not code (a handler pointer and a table address in front of a function), 8 others |
| Named only by exception tables | 29 | Only an exception would run them, and `RtlUnwind` is a stub here |
| Address taken, never called directly | 9 | **Not covered by sync entries.** They read v125, v26, or v126 and v127 |

Case Zero has the last two groups as well and judged them harmless. For the 9 (and the 3) that has not
been checked here.

## What remains unknown

- Nothing was run in the game, `skip_msr` included. "Safe" means no hazard was found in the code, not that a build was played.
- The 9 address-taken functions, and the 3 that are also called directly, need reading one by one
  before the last two options go on.
- "Unreachable" rests on searches for direct branches, whole address words, switch labels and address
  pairs within 64 instructions. An address computed another way would escape. That is what the tripwires are for.
- The speed gain here is not measured. Case Zero's numbers are not ours.
- The compiler check ran on macOS only. Windows and Linux code was only searched.
- Any change to the function list in `config/CaseWest.toml` can change all of these counts. Run the
  census again after one.
