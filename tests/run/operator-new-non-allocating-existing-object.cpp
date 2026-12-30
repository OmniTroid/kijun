// expect: exit 0
// [intro.object]/13, /14, /16, [new.delete.placement]/2, [basic.lval]/11 (S70, MODEL.md 9.1's S70 [D], 9.4's S70 [I]): the region of
// the call is the storage of x, within its lifetime; reads and writes through the int* the call's result converts to are defined with
// the empty set (x, which the result then points to, is type-accessible through int and unsigned int), so implicit object creation
// creates nothing and ends no lifetime; x keeps its value and sees the writes
#include <new>
int main() {
  int x = 1;
  int* p = static_cast<int*>(operator new(sizeof(int), &x));
  bool r1 = *p == 1 && p == &x;
  *p = 5;
  bool r2 = x == 5;
  unsigned* u = static_cast<unsigned*>(operator new(sizeof(int), &x));
  *u = 4294967295u;
  bool r3 = x == -1;
  return r1 && r2 && r3 ? 0 : 1;
}
