// expect: undefined
// [expr.dynamic.cast]/7, [intro.object]/13 (S75): the operand points to the start of storage an allocation function returned
// holding no object; implicit object creation creates no object of a class that is not an implicit-lifetime class
// ([class.prop]/8: S has a virtual function), so none of type S is within its lifetime there
#include <new>
struct S { virtual int f() { return 1; } };
int main() {
  void* m = operator new(sizeof(S));
  S* p = dynamic_cast<S*>(static_cast<S*>(m));
  operator delete(m);
  return p ? 0 : 1;
}
