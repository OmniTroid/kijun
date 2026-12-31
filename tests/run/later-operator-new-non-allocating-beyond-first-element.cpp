// expect: not in the reference yet: implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where the maximal array of the type would end the lifetime of an object outside the storage of its first element that a set of fewer implicitly created objects keeps, is not in the reference yet
// [intro.object]/13, [basic.life]/2 (S76; MODEL.md 9.4's S76 [I]): the region is 16 bytes, the maximal array of int there would end the
// int a placement new-expression created at b + 4, which a single created int keeps: a later read of *q is defined under one choice
// and undefined under the other, so the machine stops rather than choose
#include <new>
int main() {
  unsigned char* b = new unsigned char[16];
  int* q = new (b + 4) int(1);
  int* p = static_cast<int*>(operator new(16, b));
  *p = 2;
  int r = *q + *p;
  delete[] b;
  return r - 3;
}
