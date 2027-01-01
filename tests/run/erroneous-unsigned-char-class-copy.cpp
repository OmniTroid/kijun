// expect: exit 0
// [class.copy.ctor]/15, [class.copy.assign]/12: an unsigned char member and an unsigned char array member carry their
// erroneous values through the memberwise copies
struct U { unsigned char c; unsigned char a[2]; int i; };
int main() { U a; a.i = 1; U b = a; U c; c = a; return b.i + c.i - 2; }
