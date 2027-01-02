// expect: exit 0
// [class.copy.ctor]/10 and its note, [over.match.funcs.general]/9 (S91): a defaulted move constructor defined as deleted (a
// member whose move constructor is deleted) is no candidate, so the copy constructor copies the xvalue
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&&) = delete; };
struct S { M m; S() {} S(const S&) = default; S(S&&) = default; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); return b.m.v - 2; }
