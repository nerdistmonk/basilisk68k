# basilisk68k bugs

Bugs found and confirmed but not yet fixed.

## `CLKNOMEM` clears D0, so multi-byte XPRAM reads and writes go wrong

Found 2026-12-12 while porting ELinks (`nerdistmonk/elinks68k`), on the IIci ROM
(`modelid 5`), System 7.6.1. Not fixed yet.

**Symptom.** `ReadLocation` (`_ReadXPRam`, `D0 = 0x000C00E4`: 12 bytes from XPRAM
0xE4) returns only the first byte correctly. The other 11 bytes of the
`MachineLocation` record are wrong, so the latitude, longitude and GMT offset that
programs read are garbage. In ELinks, `gettimeofday()` (which subtracts the GMT
offset) returned times off by up to ±20 days.

**Cause.** The ROM's `_ReadXPRam` (IIci ROM, trap entry at 0x400b186 in the guest)
loops over the bytes. For each one it builds the clock chip command in D0, calls the
per-byte routine through the ClkNoMem vector (low memory 0x54C), stores the byte from
D2 and advances the command in D0. The per-byte wrapper (0x400b16a) saves D1, D3, D4,
A0, A1, A5 and A6, but not D0: the ROM's own ClkNoMem (ROM offset 0xB1E4) never
touches D0. basilisk68k patches ClkNoMem with the `CLKNOMEM` emul op
(`src/core/emul_op.cpp`), which ends with

```
r->d[0] = 0;
r->d[1] = r->d[2];
```

so after the first byte D0 is 0 and every later byte uses the same wrong command
(D0 `0x00003884`, D1 `0x8438` after the loop's rotate).

**Confirmed** with the gdb stub (gdb-multiarch, `set architecture m68k:68030`,
`set endian big`): a breakpoint at 0x400b186 for `D0 == 0x000C00E4`, then at the loop
(0x400b1b8, after the call at 0x400b1c0, the end at 0x400b1d4). Before the first call
D0 is `0x000Cbf10`. After every call D0 is 0, and the next commands are all
`0x00003884`. Only the first byte is right: in that run bytes 2-12 held unrelated
values, and in an earlier run, with the buffer filled with 0xA5 first, they were left
as 0xA5.

**Origin.** Inherited: upstream macemu Basilisk II has the same two lines in
`BasiliskII/src/emul_op.cpp`.

**Related.** The Quadra 900 note in `completed.md` (Closed by decision, "Quadra 900
ROM dropped") records, as an unconfirmed theory, that every XPRAM write from that ROM
decoded as register 0x01 with D1 = `0x00008438`. That is the same wrong command, so it
is probably this bug too. The same note says `CLKNOMEM` replaces all of D2 on reads,
where the ROM routine changes only its low byte.

**Proposed fix (not applied).** Drop `r->d[0] = 0;` from the `CLKNOMEM` case so D0 is
left as the ROM routine leaves it. Check afterwards: `ReadLocation` returns XPRAM
0xE4-0xEF exactly; PRAM survives a reboot; IIci and Quadra 650 boot and shut down;
`cputest` gives `bad 0`.
