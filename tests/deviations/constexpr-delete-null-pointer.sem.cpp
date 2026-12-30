// expect: ill-formed
// [expr.const.core]/2 (S63; MODEL.md 9.2 [I], docs/UNCLEAR.md): a delete-expression of the null pointer value deallocates no
// region of storage allocated within the evaluation
constexpr int f() { int* p = nullptr; delete p; return 1; }
static_assert(f() == 1);
int main() { return 0; }
