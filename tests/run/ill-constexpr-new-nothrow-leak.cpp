// expect: ill-formed
// [expr.const.core]/2.20 (S65): the storage a nothrow form allocated within the evaluation is not deallocated within it
#include <new>
constexpr int f() { int* p = new (std::nothrow) int(4); return *p; }
static_assert(f() == 4);
int main() { return 0; }
