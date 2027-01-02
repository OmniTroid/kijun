// expect: exit 0
// [expr.prim.id.unqual]/15, [class.copy.elision]/1 (S91): a returned parameter is move-eligible and moved (copy elision does not
// apply to a parameter), as is the by-value argument `static_cast<S&&>(a)`
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(S&& o) : v(o.v) { putchar(77); } };
S id(S s) { return s; }
int main() { S a; S b = id(static_cast<S&&>(a)); putchar(10); return b.v - 1; }
