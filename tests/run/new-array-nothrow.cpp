// expect: exit 0
// [expr.new]/20, [new.delete.array]/5 (S65; before, a stop): an array new-expression selecting operator
// new[](std::size_t, const std::nothrow_t&), deleted by delete[] ([new.delete.array]/6, /9)
#include <new>
int main() { int* p = new (std::nothrow) int[2]; delete[] p; return 0; }
