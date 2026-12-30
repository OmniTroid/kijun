// expect: exit 7
// [expr.const.core]/2, [class.dtor]/16, [expr.call]/2 (S61): a constexpr virtual destructor called explicitly through a pointer to
// the base class in a constant expression runs the final overrider
struct B { constexpr virtual ~B() {} };
struct D : B { int* p; constexpr D(int* q) : p(q) {} constexpr ~D() { *p = 7; } };
union U { D d; int i; constexpr U(int* q) : d(q) {} constexpr ~U() {} };
constexpr int f() { int x = 0; U u(&x); B* b = &u.d; b->~B(); u.i = 1; return x; }
static_assert(f() == 7);
int main() { return f(); }
