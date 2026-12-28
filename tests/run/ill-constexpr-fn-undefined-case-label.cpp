// expect: ill-formed
// [stmt.label]/2, [expr.const.core]/2: a case label invoking an undefined constexpr function
constexpr int f();
int g(int v) { switch (v) { case f(): return 1; } return 0; }
constexpr int f() { return 1; }
int main() { return g(1) - 1; }
