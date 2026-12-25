// expect: exit 4
// [class.member.lookup]/3, [expr.prim.id.general]/4: an enumerator's initializer in a member
// enumeration names the data member declared before it, unevaluated (formerly: 'a' was not
// declared).
struct S { int a; enum { N = sizeof(a) }; };
int main() { return S::N; }
