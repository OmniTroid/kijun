// expect: exit 22
// prints <SSS>s7s5ms3
// [class.temporary]/6: block variables of reference type with static storage duration bound to a member of a class
// temporary (the complete object extended), to an aggregate with a reference member (both temporaries extended, S44) and to
// a static_cast's result; destroyed at termination in the reverse order of their deemed construction, each temporary just
// after its reference, an aggregate's before the temporary its member binds ([class.temporary]/11)
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('S'); } ~S() { putchar('s'); putchar('0' + v); } };
struct M { int k; S s; ~M() { putchar('m'); } };
struct P { const S& m; int w; };
int f() { static const int& r = M{4, S(3)}.k; return r; }
int g() { static const P& p = P{S(5), 6}; return p.m.v + p.w; }
int h() { static const S& q = static_cast<const S&>(S(7)); return q.v; }
int main() { putchar('<'); int a = f(); a += g(); a += h(); putchar('>'); return a; }
