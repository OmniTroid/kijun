// expect: exit 0
// [basic.indet]/2: a bit-field of unsigned char type with an indeterminate value initializes an unsigned char object, and the
// memberwise copy carries it
struct B { unsigned char b : 3; int k; };
int main() { B* p = new B; p->k = 1; unsigned char d = p->b; B q = *p; int r = q.k; delete p; return r - 1; }
