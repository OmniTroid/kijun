// expect: exit 7
// [expr.const.core]/2 (S63): the same with <new>'s declarations, a modification of the new object within the evaluation
#include <new>
constexpr int f() { int* p = new int(3); *p += 4; int v = *p; delete p; return v; }
static_assert(f() == 7);
int main() { return f(); }
