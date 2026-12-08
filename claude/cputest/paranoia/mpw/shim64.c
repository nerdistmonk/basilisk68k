/* Extended variant of shim.c for paranoia64.c: MPW's 68K math functions take and
   return long double; paranoia64.c declares them FLOAT (long double) and calls these. */
#include <math.h>
long double p_fabs(long double x) { return fabs(x); }
long double p_floor(long double x) { return floor(x); }
long double p_log(long double x) { return log(x); }
long double p_pow(long double x, long double y) { return pow(x, y); }
long double p_sqrt(long double x) { return sqrt(x); }
