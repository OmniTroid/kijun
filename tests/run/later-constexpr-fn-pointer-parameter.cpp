// expect: not in the reference yet
// [expr.const.core]/2: a constexpr function with a parameter of pointer type in a constant evaluation (slice 2 of the
// constant evaluation of calls, CLAUDE.md "Next"; S52 stops)
constexpr int f(const int* p) { return *p; }
constexpr int a = 3;
static_assert(f(&a) == 3);
int main() { return 0; }
