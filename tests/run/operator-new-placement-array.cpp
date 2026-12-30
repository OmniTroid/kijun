// expect: exit 3
// [expr.new]/11, [new.delete.placement]/5 (S67): an array placement new-expression creates an array object at the start of
// storage operator new returned, of the storage's size
#include <new>
int main() { void* p = operator new(8); int* q = new (p) int[2]{1, 2}; int r = q[0] + q[1]; operator delete(p); return r; }
