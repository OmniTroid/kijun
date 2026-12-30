// expect: exit 5
// [expr.eq]/4 (S67): the pointer an allocation function returned compares equal to a copy of itself and to the placement
// new-expression's result converted to void*, which represent the same address
#include <new>
int main() {
  void* p = operator new(4);
  void* q = p;
  int* r = new (p) int(7);
  void* v = r;
  bool b = p == q && v == p && !(p != v);
  operator delete(q);
  return b ? 5 : 6;
}
