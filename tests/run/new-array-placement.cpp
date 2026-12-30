// expect: exit 0
// [expr.new]/11, /21, [new.delete.placement]/5 (S64's stop, S66): an array placement new-expression whose allocation function is
// operator new[](std::size_t, void*), in place of an automatic array of its type; the result points to the new array's initial
// element
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[2]{3, 4}; return p[1] - 4; }
