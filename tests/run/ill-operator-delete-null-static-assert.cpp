// expect: ill-formed
// [expr.const.core]/2, [dcl.pre]/13 (S67): operator delete is not constexpr ([new.delete.single]), so an invocation of it is not
// a constant expression, also for the null pointer value, on which it has no effect
constexpr int g() { operator delete(nullptr); return 1; }
static_assert(g() == 1);
int main() { return 0; }
