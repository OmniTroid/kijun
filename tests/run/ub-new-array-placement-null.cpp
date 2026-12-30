// expect: undefined
// [expr.new]/22 (S66): "If the allocation function is a non-allocating form that returns null, the behavior is undefined":
// operator new[](std::size_t, void*) returns its argument ([new.delete.placement]/5)
#include <new>
int main() { int* p = nullptr; new (p) int[2]; return 0; }
