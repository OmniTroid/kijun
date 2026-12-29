// expect: exit 235
// [basic.start.static]/2: `r`, whose constexpr constructor leaves its union without an active member, is
// constant-initialized, so the dynamic initialization of `y` before it reads r.k (235 = 5 + 20 + 7 * 30)
struct E {};
struct Opt { union { int v; E e; }; bool has; constexpr Opt() : e(), has(false) {} constexpr Opt(int x) : v(x), has(true) {} };
struct Raw { union { int v; long l; }; int k; constexpr Raw() : k(7) {} };
int f();
int y = f();
Opt a(5);
Opt b;
Raw r;
int f() { return (a.has ? a.v : 0) + (b.has ? 10 : 20) + r.k * 30; }
int main() { return y; }
