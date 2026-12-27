<!-- Additions By Martin Eastwood -->
<!-- SPDX-License-Identifier: MIT -->
# Native MWC for Titanium

> **Experimental warm-reset branch.** The download still contains the cold-tested module from main. Build the native source on this branch to test reset cleanup. In TitaniumEmu on RISC OS 5.31, the boot registers cleared but core 1 stayed parked and restart timed out. This change has yet to run on physical hardware.

This MWC 1.21 build runs the worker on the Titanium's second Cortex-A15. Start from power off with core 1 free. Load `MWC-Ti` from the [Titanium download](../downloads/MWCTitanium.zip), then run `A15Jobs.RunBASIC` and `A15Jobs.RunC` one at a time. Use `*MWCInfo` or `MWC_ReadStats` to read the native worker counters.

On a physical Titanium running RISC OS 5.49, the BASIC demo finished two core 1 jobs with checksum `FC256A09`, and the DDE C demo finished another two with checksum `B5C456E4`. Both passed after a full power cycle with zero worker faults. A warm reset retained the core release flag, so this build refused to reload. The [hardware log](../tests/Titanium.txt) records the test.

## Building

Run `sh build.sh` in this directory with GNU `arm-none-eabi-as`, `arm-none-eabi-ld` and `arm-none-eabi-objcopy` on PATH. The Titanium module is `dist/MWC-Ti,ffa`. From the repository root, run `python3 tools/package.py --titanium-module native-titanium/dist/MWC-Ti,ffa` to create the RISC OS ZIP.

The package identifies the Titanium HAL and AM5728 before releasing core 1. It uses the GP ROM release value and supplies the AM5728's 6.144 MHz generic timer rate when the firmware leaves `CNTFRQ` unset. See the [native module interface](INTERFACE.md) for SWIs and the statistics layout.

Original MWC by Andrew Youll. Additions By Martin Eastwood. [MIT licence](LICENSE)
