      PROGRAM TRAPS
      DOUBLE PRECISION A, B, C, D, Z, BIG
      Z = 0.0D0
      BIG = 1.0D300
      PRINT *, 'start'
      A = 1.0D0 / Z
      PRINT *, 'one over zero', A
      B = Z / Z
      PRINT *, 'zero over zero', B
      C = BIG
      DO 10 I = 1, 20
         C = C * BIG
   10 CONTINUE
      PRINT *, 'overflow', C
      D = DSQRT(Z - 1.0D0)
      PRINT *, 'root of minus one', D
      PRINT *, 'end'
      END
