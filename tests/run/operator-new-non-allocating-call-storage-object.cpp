// expect: exit 0
// [intro.object]/16, [new.delete.placement]/2 (S76): the pointer argument points to the int a placement new-expression created at the
// start of storage operator new returned; the read and write through the result are defined with the empty set (that int)
#include <new>
int main() {
  void* s = operator new(8);
  int* q = new (s) int(4);
  int* p = static_cast<int*>(operator new(sizeof(int), q));
  int r = *p;
  *p = 5;
  r = r * 10 + *q;
  operator delete(s);
  return r - 45;
}
