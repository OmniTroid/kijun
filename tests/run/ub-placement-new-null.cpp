// expect: undefined
// [expr.new]/22: "If the allocation function is a non-allocating form that returns null, the behavior is undefined":
// operator new(std::size_t, void*) returns its argument ([new.delete.placement]/2)
#include <new>
int main() { int* p = nullptr; new (p) int(4); return 0; }
