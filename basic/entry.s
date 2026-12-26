@ Copyright (c) RISC OS Technologies 2026. All rights reserved.
@ SPDX-License-Identifier: CDDL-1.0
.syntax unified
.arch armv7-a
.arm
.text
call:
 movw r1,#0x354a
 movt r1,#0x4131
 svc #0x7b13f
 movvs r0,#0
 bx lr
loop:
 mov r0,r5
 mov r1,r6
 blx r4
 add r6,r6,r8
 cmp r6,r7
 blo loop
done:
 b done
@ A lock must also serialize read/modify/write pairs with disjoint final bytes.
@ Worker SWIs discard the speculative batch and run it on the desktop CPU.
lock:
 svc #0x20042
 bx lr
