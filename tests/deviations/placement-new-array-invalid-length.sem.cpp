// expect: exit 7
// [expr.new]/8.2.1 (S66): an invalid bound at run time (less than zero) with the non-allocating form operator
// new[](std::size_t, void*), whose exception specification is non-throwing ([new.delete.placement]/5): no allocation function
// is called, and the value of the new-expression is the null pointer value; no exception
#include <new>
int n = -1;
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[n]; return p == nullptr ? 7 : 8; }
