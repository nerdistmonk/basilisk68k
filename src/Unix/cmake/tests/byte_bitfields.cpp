struct A {
	unsigned char b1:4;
	unsigned char b2:4;
	unsigned char c;
	unsigned short s;
	unsigned char a[4];
};

int main(void)
{
	A a;
	return !(sizeof(A) == 8 && &a.c == ((unsigned char *)&a + 1));
}
