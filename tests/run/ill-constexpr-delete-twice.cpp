// expect: ill-formed
// [expr.const.core]/2, [new.delete.single]/10 (S63): the second delete-expression has undefined behavior
constexpr int f() { int* p = new int; delete p; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
