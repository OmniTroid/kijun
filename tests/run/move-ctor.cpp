// expect: exit 1
// [class.copy.ctor]/2 (S91, lifted; S90 stopped at the user-declared move constructor): `S(S&&)` moves an xvalue
struct S { int v = 1; S() {} S(S&& o) : v(o.v) {} };
int main() { S a; S b = static_cast<S&&>(a); return b.v; }
