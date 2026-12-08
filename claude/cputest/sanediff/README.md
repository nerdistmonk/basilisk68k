# SANE differential test

`sanediff` calls the ROM's SANE packages (FP68K and Elems68K) on 47 inputs: every pair for the
binary operations, every rounding direction and precision for one-operand operations, conversions
and a subset of the arithmetic, decimal conversion both ways, and the elementary functions (about
49,000 records). Each record keeps the exact result, the CCR SANE left and SANE's environment word.

- Build: `sh build.sh [out]` (needs `gcc-m68k-linux-gnu`; uses `../paranoia/sane` for start-up code).
- Run: `SANEDIFF_OUT=/tmp/x.dat [ROM=… MODEL=… CPU=… JIT=…] ../run.sh <emulator> <label> /tmp/cputest/sanediff.bin sanediff.py`
- Compare two runs: `python3 compare.py a.dat b.dat [lines]`; differences are grouped by test as
  result, ccr, env or flags (only SANE's exception flags differ).
- Op-by-op check against fs-uae: build the emulator with `fpulog.patch` applied
  (`git apply -p1`), run with `EMUENV="FPU_LOG=/tmp/x.bin"`, then replay the log with `replay`
  (see `replay.cpp`). `gen.py` writes `inputs.h` and `inputs.txt` (run by `build.sh`).
