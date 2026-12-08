/* pow(-0, 0) the way paranoia's double build calls it: no prototypes, doubles.
   Built with shim-pow00.c by mpwrun.sh VARIANT=pow00. */
#include <stdio.h>
extern double pow();
double Zero = 0.0, One = 1.0, MinusOne = -1.0, Z, Q, Y;
static void hx(char *s, unsigned char *p, int n) { int i; printf("%s", s); for (i = 0; i < n; i++) printf("%02x", p[i]); printf("\n"); }
int main()
{
	int I;
	printf("sizeof double %d long double %d\n", (int)sizeof(double), (int)sizeof(long double));
	Z = -Zero; I = 0; Q = (double)I;
	hx("Z ", (unsigned char *)&Z, 8); hx("Q ", (unsigned char *)&Q, 8);
	Y = pow(Z, Q); hx("(-0)^0 ", (unsigned char *)&Y, 8); printf("  = %g\n", Y);
	Z = Zero; Y = pow(Z, Q); hx("(+0)^0 ", (unsigned char *)&Y, 8); printf("  = %g\n", Y);
	Z = -Zero; Q = One; Y = pow(Z, Q); hx("(-0)^1 ", (unsigned char *)&Y, 8); printf("  = %g\n", Y);
	Z = MinusOne; Q = Zero; Y = pow(Z, Q); hx("(-1)^0 ", (unsigned char *)&Y, 8); printf("  = %g\n", Y);
	return 0;
}
