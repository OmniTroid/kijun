// expect: exit 52
// [expr.const.core]/2, /9: constexpr functions reading constexpr objects of class type whose lifetime did not begin
// within the evaluation: members, array members, base class members, a union's active member, and a pointer member
// followed to another constexpr object, directly and through reference parameters (S53; before, a stop)
struct B { int b; };
struct S : B { int v; int a[3]; };
constexpr S s = {{7}, 1, {2, 3, 4}};
union U { int i; long l; };
constexpr U u = {.l = 9};
constexpr int g = 42;
struct P { const int* p; int n; };
constexpr P pp = {&g, 1};
constexpr int rv(const S& x) { return x.v; }
constexpr int ra(const S& x, int i) { return x.a[i]; }
constexpr int rb(const S& x) { return x.b; }
constexpr long rl(const U& x) { return x.l; }
constexpr int rp(const P& x) { return *x.p; }
constexpr int direct() { return s.a[1] + s.b + pp.p[0]; }
static_assert(rv(s) == 1 && ra(s, 2) == 4 && rb(s) == 7);
static_assert(rl(u) == 9 && rp(pp) == 42 && direct() == 52);
int main() { return direct(); }
