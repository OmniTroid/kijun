// expect: undefined
// [expr.add]/6 (S73): pointer arithmetic through unsigned* on the start of storage operator new returned, holding the int a
// placement new-expression created: no object of a type similar to unsigned is there under any set of implicitly created objects
#include <new>
int main() { void* p = operator new(2 * sizeof(int)); new (p) int(1); unsigned* u = static_cast<unsigned*>(p); unsigned* v = u + 1; operator delete(p); return v != u ? 0 : 1; }
