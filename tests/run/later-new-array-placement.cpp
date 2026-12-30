// expect: not in the reference yet
// [expr.new]/21, [new.delete.placement] (S64): an array placement new-expression
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[2]{3, 4}; return p[1] - 4; }
