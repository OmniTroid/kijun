// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.defns]/3, [expr.const.core]/2: the constexpr destructor of a constexpr variable calls a
// function that is not constexpr
inline void note(int) {}
struct S { int v; constexpr ~S() { if (v == 1) note(v); } };
constexpr S s{1};
int main() { return 0; }
