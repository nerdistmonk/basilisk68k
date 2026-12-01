#include <string.h>

/* Exit status: 0 for IEEE 754 little-endian, 1 for IEEE 754 big-endian, 2 for any other format. */
int main(void)
{
	const double one = 1.0;
	unsigned char b[8];

	if (sizeof one != 8)
		return 2;
	memcpy(b, &one, sizeof b);
	if (b[7] == 0x3f && b[6] == 0xf0 && b[0] == 0 && b[1] == 0)
		return 0;
	if (b[0] == 0x3f && b[1] == 0xf0 && b[7] == 0)
		return 1;
	return 2;
}
