// expect: undefined
// [class.copy.ctor]/15 with [basic.indet]/2 (MODEL.md 9.1's S72 [I], CWG2264): the memberwise copy reads the int member y,
// whose value is indeterminate ([basic.indet]/1: dynamic storage duration); Clang and GCC copy the bytes
struct A { int x, y; };
int main() { A* p = new A; p->x = 0; A b = *p; int r = b.x; delete p; return r; }
