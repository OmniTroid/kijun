// expect: ill-formed
// [expr.delete]/9, [new.delete.array]/10, [expr.const.core]/2 (S65): the array form's
#include <new>
constexpr int f() { int* p = new (std::align_val_t(16)) int[2]{1, 2}; int v = p[1]; delete[] p; return v; }
static_assert(f() == 2);
int main() { return 0; }
