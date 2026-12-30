// expect: exit 0
// [intro.object]/2, [basic.life]/9, /10 (S68): after implicit object creation's choice of int[2], a placement new-expression of an
// int at the storage's start becomes the array's first element (the corresponding direct subobject), transparently replacing it:
// the pointer converted before designates the new int, the second element keeps its value
#include <new>
int main() {
  void* p = operator new(8);
  int* q = static_cast<int*>(p);
  *q = 1;
  q[1] = 7;
  new (p) int(5);
  int r = q[0] + q[1];
  operator delete(p);
  return r - 12;
}
