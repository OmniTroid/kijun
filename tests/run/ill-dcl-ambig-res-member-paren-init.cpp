// expect: ill-formed
// [class.mem.general]/1: a member-declarator has no initializer in parentheses, and `M(1)` is no parameter-declaration
// ([dcl.fct]/1), so `Q q(M(1));` is no member-declaration
struct M { int v; M(int x) : v(x) {} };
struct Q { int w; Q(M m) : w(m.v) {} };
struct R { Q q(M(1)); };
int main() { return 0; }
