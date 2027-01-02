// expect: ill-formed
// [class.copy.ctor]/10, [class.mem.general]/4 (S91): the member `m` of the anonymous union member is a variant member of `S`
// whose selected move constructor is not trivial, so the implicit move constructor of `S` is deleted, and then no
// candidate; the copy constructor is deleted by the rvalue reference member
struct M { int v; M() = default; M(const M&) = default; M(M&& o) : v(o.v) {} };
struct S { int&& r; union { M m; int i; }; };
int main() { int x = 1; S a{static_cast<int&&>(x)}; S b = static_cast<S&&>(a); return b.r - 1; }
