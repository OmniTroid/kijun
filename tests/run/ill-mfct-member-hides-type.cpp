// expect: ill-formed
// [class.member.lookup]/3: in a member function body a member hides a namespace-scope type
struct T {}; struct S { void f() { T x; } int T; }; int main() { return 0; }
