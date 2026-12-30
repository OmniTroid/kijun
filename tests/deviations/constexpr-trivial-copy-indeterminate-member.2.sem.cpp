// expect: ill-formed
// [class.copy.ctor]/14, [basic.indet]/2, [expr.const.core]/2 (S72; MODEL.md 9.1 [I], CWG2264): the memberwise copy reads the int member y
struct A { int x, y; };
constexpr int f() { A a; a.x = 0; A b = a; return b.x; }
static_assert(f() == 0);
int main() { return 0; }
