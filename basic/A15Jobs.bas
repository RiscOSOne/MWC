REM Copyright (c) RISC OS Technologies 2026. All rights reserved.
REM A15 worker extension under CDDL-1.0. Original MIT terms in LICENSE.
REM MWCJobs for BASIC: spread work over the cores with MWC, or do it on core 0
REM if MWC isn't loaded. LIBRARY it, then PROCmwcj_init once.
REM Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
REM
REM The work is a routine in assembler, called once for each item (0 up):
REM   R0 = your argument, R1 = the item. Keep R4-R11 and R13; return with
REM   MOV PC,R14. It may run on any core, several at once, so items mustn't
REM   write the same memory. Its stack is 4 KB. VFP and NEON are fine. Most
REM   SWIs (X form, no Wimp or drawing) are run by core 0 while it waits.
REM   BL mwcj_lock%, BL mwcj_unlock%: R0 = the address of a lock word (0 at
REM      first), R1 = mwcj_mwc%. One thread at a time between them. They
REM      change R0-R3, R12 and R14.
REM
REM   PROCmwcj_start(routine%,argument%,items%,threads%)
REM      threads%: 0 one for each worker core, -1 none (all on core 0)
REM   FNmwcj_poll(cs%)  how many are left: 0 finished, -1 it crashed on a
REM      worker. Call it on null events. Without MWC this does the work, for about cs% cs.
REM   FNmwcj_wait       waits, this core helping: 0, or -1
REM   PROCmwcj_end      stops it if need be (after the items under way; one over
REM      5 seconds is killed). Always call it, once a job.
REM   PROCmwcj_vfp(on%)  TRUE once if the routine uses VFP or NEON, FALSE
REM      before the program ends: core 0 needs it when it does the work.
REM   FNmwcj_cores      worker cores: 0 without MWC
REM One job at a time.

DEF PROCmwcj_init
LOCAL P%,n%,f%
DIM mwcj_e% 133*4
P%=mwcj_e%
[OPT 0
EQUD &EA000003:EQUD &EA000009:EQUD &EA000042:EQUD &EA000049:EQUD &EA000063:EQUD &E92D4010
EQUD &E590A004:EQUD &E3A0B000:EQUD &E5900000:EQUD &E3E01102:EQUD &EB000000:EQUD &E8BD8010
EQUD &E92D40F8:EQUD &E1A04000:EQUD &E1A05001:EQUD &E3A06000:EQUD &E5947018:EQUD &E1560005
EQUD &AA000030:EQUD &E5942004:EQUD &E3570000:EQUD &A000007:EQUD &E1941F9F:EQUD &E1510002
EQUD &AA00002A:EQUD &E2813001:EQUD &E184CF93:EQUD &E35C0000:EQUD &1AFFFFF8:EQUD &EA000004
EQUD &E5941000:EQUD &E1510002:EQUD &AA000022:EQUD &E2813001:EQUD &E5843000:EQUD &E5940010
EQUD &E594C00C:EQUD &E1A0E00F:EQUD &E1A0F00C:EQUD &E2866001:EQUD &E2840008:EQUD &E3570000
EQUD &A000010:EQUD &F57FF05F:EQUD &E1901F9F:EQUD &E2411001:EQUD &E180CF91:EQUD &E35C0000
EQUD &1AFFFFFA:EQUD &E3510000:EQUD &1AFFFFDD:EQUD &F57FF05F:EQUD &E5942014:EQUD &E3520000
EQUD &13A01001:EQUD &15821000:EQUD &E3E01102:EQUD &E594C01C:EQUD &EF020071:EQUD &EA000007
EQUD &E5901000:EQUD &E2511001:EQUD &E5801000:EQUD &1AFFFFD0:EQUD &E5942014:EQUD &E3520000
EQUD &13A01001:EQUD &15821000:EQUD &E1A00006:EQUD &E8BD80F8:EQUD &E92D43F2:EQUD &E380C802
EQUD &E89103FF:EQUD &EF020071:EQUD &E59DC000:EQUD &E88C03FF:EQUD &73A00000:EQUD &E8BD83F2
EQUD &E3510000:EQUD &1A0F00E:EQUD &E92D4070:EQUD &E1A04000:EQUD &E2815003:EQUD &E3A06001
EQUD &E1942F9F:EQUD &E3520000:EQUD &1A000004:EQUD &E1843F96:EQUD &E3530000:EQUD &1AFFFFF9
EQUD &F57FF05F:EQUD &E8BD8070:EQUD &E3A06002:EQUD &E3520002:EQUD &A000002:EQUD &E1843F96
EQUD &E3530000:EQUD &1AFFFFF1:EQUD &E1A00004:EQUD &E3A01002:EQUD &E3A02000:EQUD &E3A03000
EQUD &E1A0C005:EQUD &EF020071:EQUD &EAFFFFEA:EQUD &E3510000:EQUD &1A0F00E:EQUD &E92D4010
EQUD &E3A03000:EQUD &F57FF05F:EQUD &E1902F9F:EQUD &E180CF93:EQUD &E35C0000:EQUD &1AFFFFFB
EQUD &E3520002:EQUD &281C004:EQUD &3A01001:EQUD &F020071:EQUD &E8BD8010:EQUD &E303154A
EQUD &E3441131:EQUD &EF07B13F:EQUD &63A00000:EQUD &E12FFF1E:EQUD &E1A00005:EQUD &E1A01006
EQUD &E12FFF34:EQUD &E0866008:EQUD &E1560007:EQUD &3AFFFFF9:EQUD &EAFFFFFE:EQUD &EF020042
EQUD &E12FFF1E
]
SYS "OS_SynchroniseCodeAreas",1,mwcj_e%,P%-4
mwcj_lock%=mwcj_e%+12:mwcj_unlock%=mwcj_e%+16:mwcj_ctx%=0
mwcj_mwc%=0:mwcj_n%=0:mwcj_failed%=FALSE
DIM mwcj_b% 256+8*4096+8
mwcj_b%=(mwcj_b%+7) AND NOT 7
mwcj_b%!8=0
mwcj_host%=mwcj_e%+476
mwcj_width%=0:mwcj_try%=0
FOR n%=256 TO 256+8*4096-4 STEP 1024:mwcj_b%!n%=0:NEXT
mwcj_b%!(252+8*4096)=0
n%=FNmwcj_cores
ENDPROC

DEF FNmwcj_cores
LOCAL n%,f%
IF mwcj_mwc%=0 THEN SYS "XOS_SWINumberFromString",,"MWC_Info" TO n%;f%:IF (f% AND 1)=0 THEN mwcj_mwc%=n% OR &20000
IF mwcj_mwc%=0 THEN
  mwcj_try%=FNmwcj_host(0)
  IF mwcj_try%<0 OR mwcj_try%>4 THEN mwcj_try%=0
  IF mwcj_try% THEN mwcj_lock%=mwcj_host%+48
  =mwcj_try%
ENDIF
SYS mwcj_mwc% TO ,n%;f%
IF f% AND 1 THEN =0
mwcj_lock%=mwcj_e%+12
=n%

DEF PROCmwcj_start(r%,a%,i%,t%)
LOCAL n%,h%,f%,s%
n%=FNmwcj_cores
IF t%=0 THEN t%=n%
IF t%<0 OR n%=0 THEN t%=0
IF t%>8 THEN t%=8
mwcj_b%!0=0:mwcj_b%!4=i%:mwcj_b%!8=i%:mwcj_b%!12=r%:mwcj_b%!16=a%
mwcj_b%!20=0:mwcj_b%!24=t%:mwcj_b%!28=mwcj_mwc%+4
mwcj_n%=0:mwcj_failed%=FALSE:mwcj_items%=i%
mwcj_width%=0:mwcj_grain%=8
IF t%=0 OR i%<=0 THEN ENDPROC
IF mwcj_mwc%=0 THEN mwcj_width%=t%:mwcj_b%!24=0:ENDPROC
FOR n%=0 TO t%-1
  s%=mwcj_b%+256+n%*4096
  mwcj_b%!(128+n%*8)=mwcj_b%:mwcj_b%!(132+n%*8)=s%+1024
  SYS mwcj_mwc%+1,mwcj_e%,mwcj_b%+128+n%*8,s%+4096,0,0 TO h%;f%
  IF (f% AND 1)=0 THEN mwcj_b%!(64+mwcj_n%*4)=h%:mwcj_n%+=1
NEXT
IF mwcj_n%=0 THEN mwcj_b%!24=0
ENDPROC

DEF FNmwcj_host(A%)
=USR(mwcj_host%)

DEF FNmwcj_run(B%)
LOCAL A%,p%,d%,m%
IF mwcj_width%>0 AND mwcj_b%!8>0 THEN
  p%=mwcj_b%+64
  FOR d%=1 TO mwcj_width%:mwcj_b%!(252+4096*d%)=0:NEXT
  m%=mwcj_b%!8
  IF B%=1 AND m%>mwcj_grain% THEN m%=mwcj_grain%
  IF mwcj_b%!4>4096 AND B%=1 THEN m%=1024:IF m%>mwcj_b%!8 THEN m%=mwcj_b%!8
  p%!0=mwcj_b%!12:p%!4=mwcj_b%!16:p%!8=mwcj_b%!0:p%!12=m%
  p%!16=mwcj_width%:p%!20=mwcj_b%+256:p%!24=4096
  p%!28=mwcj_host%+20:p%!32=mwcj_host%+44
  mwcj_wall%=FNmwcj_now
  d%=FNmwcj_host(p%)
  mwcj_wall%=FNmwcj_now-mwcj_wall%
  IF mwcj_wall%>=5 AND mwcj_grain%>4 THEN mwcj_grain%=mwcj_grain% DIV 2
  IF mwcj_wall%<=1 AND mwcj_grain%<64 THEN mwcj_grain%=mwcj_grain%*2
  IF d%<0 THEN mwcj_failed%=TRUE:mwcj_b%!8=0:=0
  IF d%=m% THEN mwcj_b%!0+=d%:mwcj_b%!8-=d%:=d%
  mwcj_width%=0
ENDIF
A%=mwcj_b%
=USR(mwcj_e%+4)

DEF FNmwcj_poll(c%)
LOCAL t%,d%
IF mwcj_b%!24=0 AND mwcj_b%!8>0 THEN
  t%=FNmwcj_now
  REPEAT d%=FNmwcj_run(1):UNTIL mwcj_b%!8<=0 OR FNmwcj_now-t%>=c%
ENDIF
=FNmwcj_left

DEF FNmwcj_left
LOCAL i%,s%,f%,g%,l%
IF mwcj_failed% THEN =-1
l%=mwcj_b%!8
IF l%<=0 THEN =0
IF mwcj_b%!24=0 THEN =l%
g%=FALSE
FOR i%=0 TO mwcj_n%-1
  SYS mwcj_mwc%+6,mwcj_b%!(64+i%*4) TO s%;f%
  IF f% AND 1 THEN s%=4
  IF s%=5 THEN mwcj_failed%=TRUE:mwcj_b%!4=0
  IF s%<3 OR s%>5 THEN g%=TRUE
NEXT
IF NOT g% AND mwcj_b%!8>0 THEN mwcj_failed%=TRUE
IF mwcj_failed% THEN =-1
=l%

DEF FNmwcj_wait
LOCAL l%,d%
d%=FNmwcj_run(&7FFFFFFF)
REPEAT
  l%=FNmwcj_left
  IF l%>0 THEN SYS mwcj_mwc%+21,mwcj_b%+8,l%,0,0
UNTIL l%<=0
=l%

DEF PROCmwcj_end
LOCAL i%,s%,f%,t%
mwcj_b%!4=0
IF mwcj_n%=0 THEN mwcj_b%!8=0:ENDPROC
t%=FNmwcj_now
FOR i%=0 TO mwcj_n%-1
  REPEAT
    SYS mwcj_mwc%+6,mwcj_b%!(64+i%*4) TO s%;f%
    IF FNmwcj_now-t%>500 THEN SYS mwcj_mwc%+8,mwcj_b%!(64+i%*4)
  UNTIL (s%>=3 AND s%<=5) OR (f% AND 1)
  SYS mwcj_mwc%+7,mwcj_b%!(64+i%*4)
NEXT
mwcj_n%=0:mwcj_b%!8=0
ENDPROC

DEF FNmwcj_now
LOCAL t%
IF mwcj_try% THEN
  t%=FNmwcj_host(-1)
  IF t%<0 THEN =INT((t%+2^32)/100)
  =t% DIV 100
ENDIF
SYS "OS_ReadMonotonicTime" TO t%
=t%

DEF PROCmwcj_vfp(o%)
LOCAL f%
IF o% AND mwcj_ctx%=0 THEN
  SYS "XVFPSupport_CreateContext",&80000001,32,0,0 TO mwcj_ctx%,mwcj_old%;f%
  IF f% AND 1 THEN SYS "XVFPSupport_CreateContext",&80000001,16,0,0 TO mwcj_ctx%,mwcj_old%;f%
  IF f% AND 1 THEN mwcj_ctx%=0
ELSE
  IF NOT o% AND mwcj_ctx%<>0 THEN SYS "XVFPSupport_DestroyContext",mwcj_ctx%,mwcj_old%:mwcj_ctx%=0
ENDIF
ENDPROC
