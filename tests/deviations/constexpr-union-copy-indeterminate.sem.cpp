// expect: exit 0
// [class.copy.ctor]/15, [basic.indet]/2 (S72): the implicit copy of a union copies its object representation, an
// indeterminate value included, in a constant evaluation too
union V { int i; unsigned char c; };
constexpr int f() { V* p = new V; V w = *p; delete p; w.i = 2; return w.i; }
static_assert(f() == 2);
int main() { return 0; }
