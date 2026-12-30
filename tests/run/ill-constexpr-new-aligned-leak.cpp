// expect: ill-formed
// [expr.const.core]/2.20 (S65): the storage operator new(std::size_t, std::align_val_t) allocated within the evaluation is not
// deallocated within it (no delete-expression of the subset may deallocate it, [new.delete.single]/11)
#include <new>
constexpr int f() { int* p = new (std::align_val_t(16)) int(4); return *p; }
static_assert(f() == 4);
int main() { return 0; }
