// expect: exit 7
// [expr.new]/8.2.1 (S66): the same for a braced-init-list with more initializers than the bound's elements
#include <new>
int n = 1;
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[n]{1, 2}; return p == nullptr ? 7 : 8; }
