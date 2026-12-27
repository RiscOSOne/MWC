@ Additions By Martin Eastwood
@ SPDX-License-Identifier: MIT
@
@ AM5728 platform code for MWC. The 5.31 Titanium HAL has no SMP startup
@ or doorbell device, but still owns the distributor and core 0's IRQs.
        .equ TI_GICD, 0x48211000
        .equ TI_WUGEN, 0x48281000
        .equ TI_PRCM_CPU1, 0x48243000
        .equ TI_CPU1_RSTCTRL, 0x810
        .equ TI_SGI, 1
        .equ TI_TIMER_PPI, 27             @ per-core virtual timer
        .equ TI_AUX_STATUS, 0x800
        .equ TI_AUX_ENTRY, 0x804
        .equ TI_AUX_GP_RELEASE, 0x20
        .equ TI_COUNTER_HZ, 6144000       @ fixed AM5728 generic timer clock

        .macro TI_PRIMARY_CODE
ti_name: .asciz "SMPLib"
        .balign 4
        ERR e_ti_platform, 40, "MWC: this build requires Titanium and a Cortex-A15"
        ERR e_ti_coherency, 41, "MWC: Titanium core 0 is outside the coherent cluster"
        ERR e_ti_busy, 42, "MWC: Titanium core 1 was already released (cold restart required)"

@ Check the ROM's platform name and the CPU before touching board MMIO.
@ r7 = one worker on success. May clobber r0-r4, r8-r9 and r12.
ti_identify:
        push    {lr}
        mov     r0, #18
        adr     r1, ti_name
        swi     XOS_Module
        adrvc   r0, e_ti_busy
        bvc     .Lti_reject
        mrc     p15, 0, r0, c0, c0, 0
        ubfx    r0, r0, #4, #12
        movw    r1, #0xc0f
        cmp     r0, r1
        bne     .Lti_wrong
        mrc     p15, 4, r0, c15, c0, 0    @ CBAR
        lsr     r0, r0, #15
        movw    r1, #(0x48210000 >> 15)
        cmp     r0, r1
        bne     .Lti_wrong
        mov     r0, #0
        mov     r8, #0
        mov     r9, #97                  @ HAL_PlatformName
        swi     XOS_Hardware
        bvs     .Lti_wrong
        cmp     r0, #0
        beq     .Lti_wrong
        ldr     r1, [r0]
        movw    r2, #0x6954
        movt    r2, #0x6174
        cmp     r1, r2
        bne     .Lti_wrong
        ldr     r1, [r0, #4]
        movw    r2, #0x696e
        movt    r2, #0x6d75
        cmp     r1, r2
        bne     .Lti_wrong
        ldrb    r1, [r0, #8]
        cmp     r1, #0
        bne     .Lti_wrong
        mov     r7, #1
        CLRV
        pop     {pc}
.Lti_wrong:
        adrl    r0, e_ti_platform
.Lti_reject:
        SETV
        pop     {pc}

@ Map the distributor and its banked CPU interface. Use the GIC's
@ interface count because the 5.31 HAL's CPUCount is a stub.
ti_platform:
        push    {lr}
        mov     r0, #13
        movw    r1, #(TI_GICD & 0xffff)
        movt    r1, #(TI_GICD >> 16)
        mov     r2, #0x2000
        swi     0x20068
        popvs   {pc}
        ldr     r0, [r3, #4]
        ubfx    r0, r0, #5, #3
        cmp     r0, #1
        adrlne  r0, e_nocores
        bne     .Lti_reject
        str     r3, [r11, #MW_DB]
        mov     r0, #1
        str     r0, [r11, #MW_NODB]       @ forwarded SWIs use the OS ticker
        mrc     p15, 0, r0, c1, c0, 1
        tst     r0, #0x40                @ ACTLR.SMP
        adrleq  r0, e_ti_coherency
        beq     .Lti_reject
        @ Prepare both mappings before any core has been released.
        mov     r0, #13
        movw    r1, #(TI_WUGEN & 0xffff)
        movt    r1, #(TI_WUGEN >> 16)
        mov     r2, #0x1000
        swi     0x20068
        popvs   {pc}
        add     r0, r11, #MW_EXT
        str     r3, [r0, #EX_TI_WUGEN]
        mov     r0, #13
        movw    r1, #(TI_PRCM_CPU1 & 0xffff)
        movt    r1, #(TI_PRCM_CPU1 >> 16)
        mov     r2, #0x1000
        swi     0x20068
        popvs   {pc}
        add     r0, r11, #MW_EXT
        str     r3, [r0, #EX_TI_PRCM]
        CLRV
        pop     {pc}

@ Reject a previously released core before allocating bootstrap RAM.
@ On success, r0 is the MPU_WUGEN logical address.
ti_prepare_core:
        push    {lr}
        add     r0, r11, #MW_EXT
        ldr     r3, [r0, #EX_TI_WUGEN]
        ldr     r0, [r3, #TI_AUX_STATUS]
        tst     r0, #0xf0
        adrlne  r0, e_ti_busy
        bne     .Lti_reject
        mov     r0, r3
        CLRV
        pop     {pc}

@ r0 = MPU_WUGEN mapping, r1 = physical address of the stage-1 bootstrap.
ti_start_core:
        str     r1, [r0, #TI_AUX_ENTRY]
        dsb     sy
        mov     r1, #TI_AUX_GP_RELEASE   @ AM5728 GP ROM secondary release
        str     r1, [r0, #TI_AUX_STATUS]
        dsb     sy
        sev
        CLRV
        bx      lr

@ Service_PreReset: only reset our own worker, after it has written back its
@ cache and cleared the ROM release bit. See TI SPRUHZ6L tables 4-43 and 4-79.
ti_prereset:
        push    {r0-r12, lr}
        ldr     r11, [r12]
        cmp     r11, #0
        beq     .Lti_reset_done
        ldr     r10, [r11, #MW_SC]
        cmp     r10, #0
        beq     .Lti_reset_done
        add     r3, r11, #MW_EXT
        ldr     r8, [r3, #EX_TI_WUGEN]
        ldr     r9, [r3, #EX_TI_PRCM]
        ldr     r7, [r8, #TI_AUX_STATUS]
        and     r0, r7, #0xf0
        cmp     r0, #TI_AUX_GP_RELEASE
        bne     .Lti_reset_done
        mov     r0, #1
        str     r0, [r10, #SC_RSTPARK]
        dsb     sy
        sev
        ldr     r0, [r11, #MW_DB]
        mov     r1, #2
        DBRING
        RDCNT   r4, r5
        ldr     r6, [r11, #MW_TPMS]
        mov     r0, #100
        mul     r6, r6, r0
.Lti_park_wait:
        ldr     r0, [r8, #TI_AUX_STATUS]
        tst     r0, #TI_AUX_GP_RELEASE
        beq     .Lti_parked
        RDCNT   r0, r1
        sub     r0, r0, r4
        cmp     r0, r6
        blo     .Lti_park_wait
        b       .Lti_reset_done
.Lti_parked:
        mov     r0, #1
        str     r0, [r9, #TI_CPU1_RSTCTRL]
        dsb     sy
        ldr     r0, [r9, #TI_CPU1_RSTCTRL]
        tst     r0, #1
        beq     .Lti_reset_unavailable
        mov     r0, #0
        str     r0, [r8, #TI_AUX_ENTRY]
        dsb     sy
        str     r0, [r9, #TI_CPU1_RSTCTRL] @ let the ROM park core 1 again
        dsb     sy
        b       .Lti_reset_done
.Lti_reset_unavailable:
        str     r7, [r8, #TI_AUX_STATUS]  @ keep the busy guard if reset was unavailable
        dsb     sy
.Lti_reset_done:
        pop     {r0-r12, pc}
        .endm

        .macro TI_WORKER_CODE
@ Ring core 1 only. Core 0's HAL does not expose its SGIs to DeviceV.
@ r0 = distributor mapping, r1 = target CPU mask.
ti_ring:
        tst     r1, #2
        bxeq    lr
        mov     r1, #0x20000
        orr     r1, r1, #TI_SGI
        dsb     sy
        str     r1, [r0, #0xf00]
        bx      lr

@ Once on core 1, configure only its banked registers and private IRQs.
ti_worker_enable:
        ldr     r2, [r12, #D2_DBELL]
        movw    r3, #((1 << TI_SGI) & 0xffff)
        movt    r3, #((1 << TI_TIMER_PPI) >> 16)
        ldr     r0, [r2, #0x80]          @ GICD_IGROUPR0
        bic     r0, r0, r3
        str     r0, [r2, #0x80]
        str     r3, [r2, #0x100]         @ GICD_ISENABLER0
        add     r2, r2, #0x1000          @ GICC
        mov     r0, #0xf0
        str     r0, [r2, #4]             @ GICC_PMR
        mov     r0, #3
        str     r0, [r2, #8]             @ GICC_BPR
        mov     r0, #1
        str     r0, [r2]                 @ GICC_CTLR: Group 0 to IRQ
        dsb     sy
        isb
        bx      lr

@ r4 retains the full IAR, including the SGI's sending CPU, until EOI.
ti_worker_irq:
        ldr     r3, [r12, #D2_DBELL]
        add     r3, r3, #0x1000
        ldr     r4, [r3, #0xc]
        ubfx    r0, r4, #0, #10
        cmp     r0, #1020
        mvnhs   r0, #0
        bx      lr
ti_worker_eoi:
        ldr     r3, [r12, #D2_DBELL]
        add     r3, r3, #0x1000
        str     r4, [r3, #0x10]
        dsb     sy
        bx      lr

@ Core 1's last writes before the reboot. The WUGEN acknowledgement is
@ visible to core 0 even after this core has left the coherent domain.
ti_reset_park:
        cpsid   aif
        ldr     r8, [r12, #D2_TI_WUGEN]
        mov     r0, #0
        TMRCTL  r0
        isb
        bl      l1_clean
        mrc     p15, 0, r0, c1, c0, 0
        bic     r0, r0, #4
        mcr     p15, 0, r0, c1, c0, 0
        isb
        dsb     sy
        mrc     p15, 0, r0, c1, c0, 1
        bic     r0, r0, #0x40
        mcr     p15, 0, r0, c1, c0, 1
        isb
        dsb     sy
        ldr     r0, [r8, #TI_AUX_STATUS]
        bic     r0, r0, #TI_AUX_GP_RELEASE
        str     r0, [r8, #TI_AUX_STATUS]
        dsb     sy
1:      wfi
        b       1b
        .endm
