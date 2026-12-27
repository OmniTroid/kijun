// expect: ill-formed
// [expr.eq]/4: the address one past the end of a complete object (`&s.n + 1`, past `s`) and the address of another
// complete object
struct S { int m; int n; } s;
int g;
constexpr bool b = &s.n + 1 != &g;
int main() { return 0; }
