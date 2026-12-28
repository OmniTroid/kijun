// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2: a constexpr variable initialized by an invocation of an undefined constexpr function ([dcl.constexpr]/1's example `small(2)`)
constexpr int f();
constexpr int x = f();
constexpr int f() { return 1; }
int main() { return 0; }
