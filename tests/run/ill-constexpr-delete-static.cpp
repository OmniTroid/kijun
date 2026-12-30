// expect: ill-formed
// [expr.const.core]/2 (S63): the delete-expression does not deallocate storage allocated within the evaluation (g has
// static storage duration)
int g;
constexpr int f() { int* p = &g; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
