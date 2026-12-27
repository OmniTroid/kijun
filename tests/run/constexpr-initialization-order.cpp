// expect: exit 12
// [basic.start.static]/2: a constexpr variable is constant-initialized ([dcl.constexpr]/6, [expr.const.init]/5),
// before any dynamic initialization: a dynamic initializer defined before it reads its value, also that of a
// copy of a constexpr object and of a static data member defined constexpr after its use
int f();
int a = f();
struct S { static const int n; };
int b = S::n;
struct P { int x, y; };
constexpr int c = 7;
constexpr P p{1, 2};
constexpr P q = p;
constexpr int S::n = 2;
int f() { const int* x = &c; const P* y = &q; return *x + y->y; }
int main() { return a + b + q.x; }
