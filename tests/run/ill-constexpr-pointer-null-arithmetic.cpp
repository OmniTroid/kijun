// expect: ill-formed
// [expr.add]/4: the null pointer value plus an integer that is not zero has undefined behavior
constexpr int* p = nullptr;
static_assert(p + 1 != nullptr);
int main() { return 0; }
