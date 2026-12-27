// expect: exit 2
// [expr.const.init]/6, /7: a reference is potentially-constant, so one whose initializer is a constant expression
// is usable in constant expressions, without constexpr; its address and, for a usable object, its value are
// constants
int g;
int& r = g;
const int c = 2;
const int& rc = c;
int& r2 = r;
constexpr int* p = &r;
constexpr int x = rc;
static_assert(p == &g && &r2 == &g && rc == 2);
struct S { int a; int b; } s;
S& rs = s;
static_assert(&rs.b == &s.b);
enum { E = rc };
int main() { return E; }
