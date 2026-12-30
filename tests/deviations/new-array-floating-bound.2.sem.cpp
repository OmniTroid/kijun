// expect: exit 2
// [expr.new]/8 (S65): a constant bound of a floating-point type, 2.5 converted to 2
#include <new>
int main() { int* p = new int[2.5]{1, 2}; int v = p[1]; delete[] p; return v; }
