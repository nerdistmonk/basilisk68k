/* The double shim, printing what it gets from paranoia's K&R call and from pow. */
#include <stdio.h>
#include <math.h>
static void hx(char *s, unsigned char *p, int n) { int i; printf("%s", s); for (i = 0; i < n; i++) printf("%02x", p[i]); printf("\n"); }
double p_pow(double x, double y)
{
	long double r = pow(x, y);
	double d = r;
	hx("  shim x ", (unsigned char *)&x, 8); hx("  shim y ", (unsigned char *)&y, 8);
	hx("  pow ext ", (unsigned char *)&r, sizeof r); hx("  ret dbl ", (unsigned char *)&d, 8);
	return d;
}
