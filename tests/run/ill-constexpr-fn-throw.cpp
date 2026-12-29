// expect: ill-formed
// [expr.const.core]/2: a construction of an exception object that the evaluation does not destroy (S52)
constexpr int f(int x) { if (x < 0) throw 1; return x; }
static_assert(f(-1) == 0);
int main() { return 0; }
