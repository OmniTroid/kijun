// expect: exit 0
// [dcl.fct.def.default]/5 (S91): a move constructor defaulted outside its class is user-provided and implicitly defined there,
// moving member by member
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&& o) : v(o.v) { putchar(77); } };
struct S { M m; S() {} S(S&&); };
S::S(S&&) = default;
int main() { S a; S b = static_cast<S&&>(a); putchar(10); return b.m.v - 2; }
