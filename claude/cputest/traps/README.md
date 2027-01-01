FPU exception traps: which Mac software turns them on
====================================================

We do not implement them (see claude/unimplemented.md). These tools find
software that wants them.

    fpcrlog.patch   print each new FPCR value per Mac application
    trap.f          Fortran program that divides by zero, overflows, etc.

Apply the patch in a throwaway worktree, build, and run with `jit false`:

    git worktree add /tmp/trapbuild HEAD
    cd /tmp/trapbuild && git apply claude/cputest/traps/fpcrlog.patch && sh ./build_release

Lines like `PROBE fpcr [name] 3400` go to stderr. A value with any of
0xff00 set means traps are on: BSUN 8000, SNAN 4000, OPERR 2000, OVFL 1000,
UNFL 0800, DZ 0400, INEX2 0200, INEX1 0100.

Seen so far (2027-01-01): Absoft MacFortran 2.4 running trap.f (options M,
68020/030, and P, 68881) set 3400. Student MATLAB changed only the rounding
mode.
