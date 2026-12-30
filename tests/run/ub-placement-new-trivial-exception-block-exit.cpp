// expect: undefined
// [class.dtor]/18 (MODEL.md 9.1 [I], as for an explicit destructor call's): an aggregate with a trivial destructor whose
// placement re-creation ended by an exception, destroyed at block exit where no object of its type is
#include <new>
int f() { throw 1; }
struct S { int v; };
int main() {
  try { S s{1}; new (&s) S{f()}; } catch (int) {}
  return 0;
}
