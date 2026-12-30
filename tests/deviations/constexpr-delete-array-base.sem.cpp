// expect: ill-formed
// [expr.delete]/3, [expr.const.core]/2 (S64): the static type of the elements an array delete expression deletes is not
// similar to their dynamic type, though its destructor is virtual: undefined, so no core constant expression
struct B { int b = 1; constexpr virtual ~B() {} };
struct D : B { int x = 2; };
constexpr int f() { B* p = new D[2]; delete[] p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
