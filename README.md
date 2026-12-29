<!-- Additions By Martin Eastwood -->
<!-- SPDX-License-Identifier: MIT -->
# MWCJobs for A15Emulate and Titanium

Run independent ARM jobs on up to four Mac worker threads from BBC BASIC or 32-bit C under RISC OS 5. The included **!Cores** monitor shows worker activity, completed items, serial retries and failed batches.

**[Download A15Jobs.zip for RISC OS](https://github.com/RiscOSOne/MWC/raw/refs/heads/main/downloads/A15Jobs.zip)** · [Guest instructions](A15Jobs/ReadMe%2Cfff) · [C interface](A15Jobs/h/mwcjobs)

## Does this support a dual-core Titanium?

The A15Emulate package runs up to four workers on the Mac. The separate Titanium package runs a native worker on the second Cortex-A15 of the [Elesar Titanium motherboard](https://shop.elesar.co.uk/image/data/brief-ti22.pdf).

**[Download MWCTitanium.zip](https://github.com/RiscOSOne/MWC/raw/refs/heads/main/downloads/MWCTitanium.zip)** · [Load MWC-Power and restart with `*MWCReset`](native-titanium)

The ZIP includes the tested MWC-Power module, BBC BASIC and DDE C demos, and their source. Extract it into a fresh directory to avoid mixing it with the earlier MWC-Ti build. The test ROM is separate.

## Titanium 5.49 ROM and SoftLoad instructions

**[Download Ti549G20.zip](https://github.com/RiscOSOne/MWC/raw/refs/heads/main/downloads/Ti549G20.zip)** · [ZIP checksums](downloads/SHA256SUMS)

For the **Elesar Titanium AM5728 only**. This ZIP includes RISC OS 5.49 with TiPCIFix 0.20 and the NVMe shutdown changes tested below, plus SoftLoad and a checked launcher. SoftLoad restarts the computer using the ROM image in RAM. **It does not flash the board.** Keep the trial outside `!Boot` and automatic SoftLoad directories.

1. Back up your data. Extract the ZIP into a fresh directory with a RISC OS archive tool that preserves ARC0 filetypes. Keep all six files together in `TiROM020`. You need SharedCLibrary 5.46 or later.
2. Save your work and close applications. Start with core 1 free. If running MWC-Power, use `*MWCReset` first as on the test board. Wait for the desktop and leave MWC unloaded.
3. **Double-click `Run020` only when ready to restart immediately.** Alternatively, make `TiROM020` current and enter `Obey Run020` at the star prompt. The launcher checks the platform, rejects loaded MWC, SMPLib or SMPHelper modules, and verifies the ROM length and CRC before invoking SoftLoad. If a check fails, correct the error before retrying. Running SoftLoad directly skips these checks.
4. After the desktop returns, check `*FX0` for RISC OS 5.49 and `*Help TiPCIFix` for 0.20. With an NVMe drive fitted, check `*TiPCIFix` for the root and endpoint link speeds and `*NVMeFS_DriveMap` for your expected volumes.
5. Follow the [MWC-Power loading and reset instructions](native-titanium) to run both demos. After each `*MWCReset`, check the version and reload MWC-Power.

To return to the usual ROM, shut down normally and power off. With no automatic loader configured, the next power-on uses the installed ROM.

The ROM file `Ti549G20` (type `&FE5`) is 5,242,880 bytes, CRC-16 `&0F5C`. If the ROM check fails, extract a fresh copy and verify its SHA-256 against `b5572671832e8f484dcbab7714834f49654a4b06c24ce96a3646a355f558b520`.

TitaniumEmu rejected a one-byte change and a truncated image, then booted the intact image through [Run020](titanium-softload/Run020%2Cfeb) and [CheckROM](titanium-softload/CheckROM%2Cfff). The hardware test below used the same ROM and SoftLoad executable with an earlier launch procedure.

The unmodified SoftLoad executable comes from RISC OS Open ABRelease. Its Apache 2.0 licence is in `SLLicence`. The ROM components retain their own licences. The launcher and checker use CDDL-1.0. MWC retains its MIT licence.

## Real Titanium Test Results

### TiPCIFix 0.20 — 10/10 warm resets passed

On 28 December 2026, a physical dual-core Elesar Titanium completed **10 consecutive `*MWCReset` warm resets** without freezing. The board ran RISC OS 5.49 (22 Nov 2026) with the softloaded `Ti549G20` ROM (TiPCIFix 0.20, CRC `&0F5C`) and MWC-Power build 121, level 17.

RISC OS ran on core 0. After each reset, `MWC_ReadStats` showed core 1's completed job count rising from zero to two after BBC BASIC and to four after DDE C. Core 1 finished **40 jobs with no kills or faults**. The totals exclude the preparatory stock reset and the initial SoftLoad checks.

| Check | Warm resets passed | Result on each reset |
| --- | ---: | --- |
| BBC BASIC Mandelbrot | 10/10 | 2 jobs on core 1, checksum `FC256A09` |
| DDE C Mandelbrot | 10/10 | 2 jobs on core 1, checksum `B5C456E4` |
| SK704 PCIe | 10/10 | Gen 2 ×1 at both root port and endpoint |
| NVMe | 10/10 | Both volumes mapped and both file samples matched their SHA-256 baselines |

PCIe and NVMe checks ran before and after each demo pair. The NVMe checks read 126 bytes from `NVMe::4` and 536 bytes from `NVMe::5`. They did not test writes.

The fourth-reset freeze seen with TiPCIFix 0.18 and 0.19 did not recur. Its cause remains unconfirmed.

### Earlier Titanium download — cold boot

Both demos passed on a physical dual-core Titanium running RISC OS 5.49 (22 Nov 2026), after a full power cycle. `MWC_ReadStats` recorded zero core 1 runs before either demo started.

| Demo | Jobs finished on core 1 | Checksum | Worker faults |
| --- | ---: | --- | ---: |
| [BBC BASIC Mandelbrot](screenshots/titanium-basic.png) | 2 | `FC256A09` | 0 |
| [DDE C Mandelbrot](screenshots/titanium-c.png) | 2 | `B5C456E4` | 0 |

In that earlier test, the subsequent warm reset preserved the core 1 release flag. MWC refused to reload, so neither demo could run on core 1 on that boot. [Hardware test log](tests/Titanium.txt)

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
