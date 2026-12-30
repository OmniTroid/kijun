// expect: exit 1
// [expr.new]/8.2.1 (S65): -0.5 invalid with a nothrow form: the null pointer value
#include <new>
int main() { double d = -0.5; int* p = new (std::nothrow) int[d]; return p == nullptr; }
