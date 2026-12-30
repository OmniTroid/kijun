// expect: ill-formed
// [expr.const.core]/2 (S63): the new-expression's allocated storage is not deallocated within the evaluation
constexpr int f() { int* p = new int(3); return *p; }
static_assert(f() == 3);
int main() { return 0; }
