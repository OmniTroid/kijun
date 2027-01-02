// expect: not in the reference yet
// [class.copy.ctor]/2: a user-declared move constructor (S90: the stop narrowed to it; before, at the rvalue reference)
struct S { int v = 1; S() {} S(S&& o) : v(o.v) {} };
int main() { S a; S b = static_cast<S&&>(a); return b.v; }
