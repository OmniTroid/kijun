// expect: ill-formed
// [expr.unary.op]/1: indirection through the null pointer value has undefined behavior, not a constant expression
// ([expr.const.core]/2)
constexpr int* p = nullptr;
static_assert(*p == 0);
int main() { return 0; }
