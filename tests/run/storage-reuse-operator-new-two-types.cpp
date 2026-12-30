// expect: exit 0
// [basic.life]/2 (S69): in the storage of an allocation function call, a double created over the int implicit object creation
// created there, whose lifetime ends
#include <new>
int main() {
  void* p = operator new(8);
  int* q = static_cast<int*>(p);
  *q = 1;
  double* d = new (p) double(2.0);
  double r = *d;
  operator delete(p);
  return r == 2.0 ? 0 : 1;
}
