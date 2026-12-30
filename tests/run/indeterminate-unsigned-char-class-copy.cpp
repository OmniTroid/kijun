// expect: exit 0
// [class.copy.ctor]/14, [class.copy.assign]/12 with [basic.indet]/2: the implicit copy constructor and copy assignment are
// memberwise, and an unsigned char member and the elements of an unsigned char array member carry their indeterminate values
// (before S72, a stop)
struct U { unsigned char c; unsigned char a[2]; int i; };
int main() { U* p = new U; p->i = 1; U b = *p; U c; c = *p; U d = b; int r = b.i + c.i + d.i - 3; delete p; return r; }
