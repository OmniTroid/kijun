// expect: exit 0
// [class.copy.ctor]/15 (S91): a move constructor defaulted on its first declaration moves member by member, each member of
// class type from an xvalue, so `M`'s move constructor runs; the defaulted copy constructor copies
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&& o) : v(o.v) { putchar(77); } };
struct S { int k = 1; M m; M n[2]; S() {} S(const S&) = default; S(S&&) = default; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); S c = a; putchar(10); return b.k + b.m.v + b.n[1].v + c.m.v - 7; }
