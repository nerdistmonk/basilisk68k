/* Like the reviewer's shim: MPW's math functions return extended, but paranoia.c
   (no __STDC__ without -ansi on) declares them double, so it calls these instead.
   paranoia.c calls them without prototypes, so MPW SC passes 12-byte extended arguments, which these
   read as 8-byte doubles (pow00.c shows it). The reviewer's shim has the same mismatch. */
#include <math.h>
double p_fabs(double x) { return fabs(x); }
double p_floor(double x) { return floor(x); }
double p_log(double x) { return log(x); }
double p_pow(double x, double y) { return pow(x, y); }
double p_sqrt(double x) { return sqrt(x); }
