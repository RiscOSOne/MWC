<!-- Additions By Martin Eastwood -->
<!-- SPDX-License-Identifier: MIT -->
# MWCJobs for A15Emulate and Titanium

> **Experimental warm-reset branch.** The download still contains the cold-tested module from main. Build the native source on this branch to test reset cleanup. In TitaniumEmu on RISC OS 5.31, the boot registers cleared but core 1 stayed parked and restart timed out. This change has yet to run on physical hardware.

Run independent ARM jobs on up to four Mac worker threads from BBC BASIC or 32-bit C under RISC OS 5. The included **!Cores** monitor shows worker activity, completed items, serial retries and failed batches.

**[Download A15Jobs.zip for RISC OS](https://github.com/RiscOSOne/MWC/raw/refs/heads/main/downloads/A15Jobs.zip)** · [Guest instructions](A15Jobs/ReadMe%2Cfff) · [C interface](A15Jobs/h/mwcjobs)

## Does this support a dual-core Titanium?

The A15Emulate package runs up to four workers on the Mac. The separate Titanium package runs a native worker on the second Cortex-A15 of the [Elesar Titanium motherboard](https://shop.elesar.co.uk/image/data/brief-ti22.pdf).

The Titanium package includes the native MWC module. [Titanium download](downloads/MWCTitanium.zip) · [Setup and build instructions](native-titanium)

## Real Titanium Test Results

Both demos passed on a physical dual-core Titanium running RISC OS 5.49 (22 Nov 2026), after a full power cycle. `MWC_ReadStats` recorded zero core 1 runs before either demo started.

| Demo | Jobs finished on core 1 | Checksum | Worker faults |
| --- | ---: | --- | ---: |
| [BBC BASIC Mandelbrot](screenshots/titanium-basic.png) | 2 | `FC256A09` | 0 |
| [DDE C Mandelbrot](screenshots/titanium-c.png) | 2 | `B5C456E4` | 0 |

The warm reset preserved the core 1 release flag. MWC refused to reload, so neither demo could run on core 1 on that boot. [Hardware test log](tests/Titanium.txt)

## See it running

The BASIC demo drew the same Mandelbrot image in **1.30 seconds on one worker and 0.35 seconds on four**. The graph on the left records the run, with a separate history for each worker. The title above the image gives the elapsed times and checksum.

[![BBC BASIC Mandelbrot alongside the four worker graphs in !Cores](screenshots/basic.png)](screenshots/basic.png)

The DDE C demo took **1.29 seconds on one worker and 0.35 seconds on four**. Both desktop captures are from the signed A15Emulate viewer on an Apple M2 Pro at 1920 × 1080. Click either image for the full-resolution screenshot. Timings vary with host load and JIT warm-up.

[![C Mandelbrot demo and completed jobs in the A15Emulate !Cores window](screenshots/c.png)](screenshots/c.png)

## Try it in A15Emulate

1. Use an A15Emulate build with the MWCJobs host service. Look in **HostFS3:$.Utilities.A15Jobs** first. If the folder is missing, extract [A15Jobs.zip](downloads/A15Jobs.zip) with a RISC OS archive tool that preserves ARC0 filetypes. GitHub’s source download uses HostFS filename suffixes instead.
2. Open **!Cores**, then double-click **RunBASIC** or **RunC**. Run one demo at a time. Click the picture to repeat it.
3. Run **Check** for BASIC or **CheckC** for C. Allow each to finish. These overwrite their corresponding Log files in the folder. A deliberate worker fault is part of the tests.

No !Boot changes are needed. Leave board-specific MWC modules unloaded. If the emulator lacks the service, copying the guest files alone cannot add parallel execution.

## What runs in parallel in A15Emulate

The desktop runs on one emulated ARM CPU. The guest library dispatches batches of independent ARM routines. Each worker uses a separate ARM JIT and floating-point state. The emulator checks and merges results when the batch finishes. The main CPU waits during a batch. Return to the Wimp between polls to keep the desktop responsive.

- Keep each worker within its 8 MiB working set. Initialise memory before dispatch and use independent output regions.
- Locks, operating system calls and detected write conflicts can cause a serial retry. Invalid accesses can fail a job.
- The A15Emulate host service uses the MWCJobs API. The Titanium package supplies the native MWC module SWIs for software written to use them.
- Iris 2.00 ARM32 used 14 four-worker batches for 433 startup items in our tests. The trace showed no additional MWC batches during video playback. Video decoding and Metal presentation are separate emulator features.

## A15Emulate test results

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

## Credits and licence

Original MWCJobs, !Cores and MWC by Andrew Youll, copyright 2026. Additions By Martin Eastwood. The repository and both guest packages use the [MIT licence](LICENSE).
