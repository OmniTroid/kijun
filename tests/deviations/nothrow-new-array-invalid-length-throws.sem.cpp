// expect: exit 3
// [expr.new]/8.2.1 (S65): an invalid bound at run time (less than zero) with a nothrow form: no allocation function is
// called, and the value of the new-expression is the null pointer value; no exception
#include <new>
int t(int n) { int* p = new (std::nothrow) int[n]; return p == nullptr; }
int main() { return t(-1) ? 3 : 0; }
