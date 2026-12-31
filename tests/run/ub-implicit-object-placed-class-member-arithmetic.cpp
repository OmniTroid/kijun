// expect: undefined
// [expr.add]/4, [basic.compound]/3 (S73): an int* converted from operator new's result before a placement new-expression created
// an S there points to S's first member, no array element under any set of implicitly created objects: q + 2 is outside it
#include <new>
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); int* q = static_cast<int*>(p); new (p) S{1, 2}; int* r = q + 2; operator delete(p); return r != q ? 0 : 1; }
