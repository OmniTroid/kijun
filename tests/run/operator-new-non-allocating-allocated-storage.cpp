// expect: exit 0
// [intro.object]/16 (S70): the non-allocating call at the start of storage operator new returned holding no object returns that
// pointer, whose objects S68's lazy choice decides at the first access (an array of int)
#include <new>
int main() {
  void* s = operator new(8);
  int* p = static_cast<int*>(operator new(sizeof(int), s));
  p[1] = 4;
  *p = 3;
  int r = p[0] + p[1];
  operator delete(s);
  return r == 7 ? 0 : 1;
}
