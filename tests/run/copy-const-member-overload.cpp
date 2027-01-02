// expect: exit 0
// [class.copy.ctor]/15 (S91): a memberwise copy initializes a const member, and the elements of an array of const elements,
// from the const glvalue `x.m`, so overload resolution selects `M(const M&)` over `M(M&)` also where the class's copy
// constructor takes `S&` (`N` has only `N(N&)`)
extern "C" int putchar(int);
struct M { int v = 1; M() {} M(M& o) : v(o.v) { putchar(110); } M(const M& o) : v(o.v) { putchar(99); } };
struct N { int w = 2; N() {} N(N& o) : w(o.w) { putchar(78); } };
struct S { const M m; const M a[2]; N n; S() {} };
int main() { S s; S t = s; putchar(10); return t.m.v + t.a[1].v + t.n.w - 4; }
