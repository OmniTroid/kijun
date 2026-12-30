// expect: exit 1
// [expr.new]/8.1's fourth bullet, /8.2.1 (S65): more initializers than elements at run time with a nothrow form: the null
// pointer value, no exception
#include <new>
int t(int n) { int* p = new (std::nothrow) int[n]{1, 2, 3}; return p == nullptr; }
int main() { return t(2); }
