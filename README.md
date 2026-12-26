<!-- Copyright (c) RISC OS Technologies 2026. All rights reserved. -->
<!-- SPDX-License-Identifier: CDDL-1.0 -->
# MWCJobs for A15Emulate

Run independent ARM jobs on up to four Mac worker threads from BBC BASIC or 32-bit C under RISC OS 5. The included **!Cores** monitor shows worker activity, completed items, serial retries and failed batches.

**[Download A15Jobs.zip for RISC OS](https://github.com/RiscOSOne/MWC/raw/refs/heads/main/downloads/A15Jobs.zip)** · [Guest instructions](A15Jobs/ReadMe%2Cfff) · [C interface](A15Jobs/h/mwcjobs)

## Does this support a dual-core Titanium?

This release targets **A15Emulate on a Mac**. Its four worker threads run on the host. They do not represent four emulated CPUs.

The [Elesar Titanium motherboard](https://shop.elesar.co.uk/image/data/brief-ti22.pdf) uses a dual-core TI AM5728. A native Titanium version would need a matching MWC module to start and manage core 1 while core 0 runs RISC OS. The BASIC and C libraries can detect a native MWC service, but this package does not include a Titanium module. The supplied Pi 4 and i.MX6 hardware builds are for other boards. No physical Titanium test is claimed here.

## See it running

The BASIC demo drew the same Mandelbrot image in **1.30 seconds on one worker and 0.35 seconds on four**. The graph on the left records the run, with a separate history for each worker. The title above the image gives the elapsed times and checksum.

[![BBC BASIC Mandelbrot alongside the four worker graphs in !Cores](screenshots/basic.png)](screenshots/basic.png)

The DDE C demo took **1.29 seconds on one worker and 0.35 seconds on four**. Both desktop captures are from the signed A15Emulate viewer on an Apple M2 Pro at 1920 × 1080. Click either image for the full-resolution screenshot. Timings vary with host load and JIT warm-up.

[![C Mandelbrot demo and completed jobs in the A15Emulate !Cores window](screenshots/c.png)](screenshots/c.png)

## Try it

1. Use an A15Emulate build with the MWCJobs host service. Look in **HostFS3:$.Utilities.A15Jobs** first. If the folder is missing, extract [A15Jobs.zip](downloads/A15Jobs.zip) with a RISC OS archive tool that preserves ARC0 filetypes. GitHub’s source download uses HostFS filename suffixes instead.
2. Open **!Cores**, then double-click **RunBASIC** or **RunC**. Run one demo at a time. Click the picture to repeat it.
3. Run **Check** for BASIC or **CheckC** for C. Allow each to finish. These overwrite their corresponding Log files in the folder. A deliberate worker fault is part of the tests.

No !Boot changes are needed. Leave board-specific MWC modules unloaded. If the emulator lacks the service, copying the guest files alone cannot add parallel execution.

## What runs in parallel

The desktop runs on one emulated ARM CPU. The guest library dispatches batches of independent ARM routines. Each worker uses a separate ARM JIT and floating-point state. The emulator checks and merges results when the batch finishes. The main CPU waits during a batch. Return to the Wimp between polls to keep the desktop responsive.

- Keep each worker within its 8 MiB working set. Initialise memory before dispatch and use independent output regions.
- Locks, operating system calls and detected write conflicts can cause a serial retry. Invalid accesses can fail a job.
- This port provides the MWCJobs API. It does not supply native SMP, the hardware MWC module SWIs or automatic threading for existing applications.
- Iris 2.00 ARM32 used 14 four-worker batches for 433 startup items in our tests. The trace showed no additional MWC batches during video playback. Video decoding and Metal presentation are separate emulator features.

## Test results

The following checks ran on 26 December 2026. These are standalone test runs, separate from the desktop demos shown above.

| Test | Observed result | Log |
|---|---|---|
| BASIC jobs | Every item ran exactly once. Cancellation and deliberate failure passed. | [LogB](tests/LogB.txt) |
| BASIC examples | Zero differing VFP points, matching lock totals and all 16 SWI blocks correct. | [LogBX](tests/LogBX.txt) |
| C jobs | Matching B5C456E4 checksum. One worker took 1.19 s and four took 0.35 s. | [LogC](tests/LogC.txt) |
| C examples | VFP, lock, SWI, eight expected error returns and one poll-word wake passed. | [LogCX](tests/LogCX.txt) |

## Sources and rebuilding

- [A15Jobs](A15Jobs) contains the runnable package, C sources, headers, assembler and link library. Set the DDE paths on RISC OS, then run **BuildDDE** in a working copy.
- [basic](basic) contains the readable programs, worker engine and A15 entry routine. With the RISC OS BASIC tokenizer on PATH, run `sh tools/basic.sh` in the repository root. Set `TOKENIZE` to specify its path. The five rebuilt programs were compared byte for byte with the shipped versions.
- [artwork](artwork) contains the !Cores icon sources. The runnable application includes both sprite sizes.
- [emulator](emulator) contains the [host service](emulator/a15_jobs.h) and [integration patch](emulator/MWCJobs.patch) for the earlier A15Emulate SpriteSource tree. The patch already includes the header. Check with `git apply --check` against that baseline before applying it. Skip this step on builds that already include A15Jobs. The full emulator and ROM are separate.
- Run `python3 tools/package.py` to package the tracked guest files and check the archived bytes and filetypes. The [ZIP checksum](downloads/SHA256SUMS) identifies the tested download.

## Credits and licences

Original MWCJobs and !Cores by Andrew Youll, copyright 2026, under the [MIT licence](LICENSE-MIT). A15 extensions and new material copyright RISC OS Technologies 2026 under [CDDL 1.0](LICENSE-CDDL). The guest package includes both licences.
