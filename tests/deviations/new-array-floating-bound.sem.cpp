// expect: exit 9
// [expr.new]/8 (S65): the bound is implicitly converted to std::size_t ([conv.fpint]/1: 2.75 truncated to 2)
#include <new>
int main() { double d = 2.75; int* p = new int[d]{4, 5}; int v = p[0] + p[1]; delete[] p; return v; }
