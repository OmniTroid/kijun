// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2: the copy carries the erroneous value of an unsigned char member; reading it is erroneous
struct U { unsigned char c; int i; };
int main() { U a; a.i = 1; U b = a; return b.c; }
