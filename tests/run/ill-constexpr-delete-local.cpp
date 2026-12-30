// expect: ill-formed
// [expr.const.core]/2 (S63): the delete-expression's operand points to an object with automatic storage duration
constexpr int f() { int x = 0; int* p = &x; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
