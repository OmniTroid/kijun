// expect: not in the reference yet
// [class.copy.ctor]/3: a move constructor, and a cast to an rvalue reference
struct S { int v = 1; S() {} S(S&& o) : v(o.v) {} };
int main() { S a; S b = static_cast<S&&>(a); return b.v; }
