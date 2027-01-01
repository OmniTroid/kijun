// expect: exit 9
// [dcl.fct.def.default]/2: a member whose copy constructor takes `M&` makes the implicitly declared copy constructor of S take
// `S&` ([class.copy.ctor]/7); one declared `S(S&)` and explicitly defaulted outside the class copies the member by it (S86)
struct M { int v; M() : v(4) {} M(M& o) : v(o.v + 5) {} };
struct S { M m; S() {} S(S&); };
S::S(S&) = default;
int main() { S a; S b(a); return b.m.v; }
