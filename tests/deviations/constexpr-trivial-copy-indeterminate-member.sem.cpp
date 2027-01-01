// expect: ill-formed
// [class.copy.ctor]/15, [basic.indet]/2, [expr.const.core]/2 (S72; MODEL.md 9.1 [I], CWG2264): the memberwise copy reads the int member y
// the copy in a constant evaluation
struct A { int x, y; };
constexpr int f() { A* p = new A; p->x = 0; A b = *p; int r = b.x; delete p; return r; }
static_assert(f() == 0);
int main() { return 0; }
