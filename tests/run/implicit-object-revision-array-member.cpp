// expect: exit 0
// [intro.object]/13, /14 (S73): an access through int* chose int[3] at the start, used only through the start; an access
// through a T* (T has an array of int as its first member) revises the choice to an array of T, the int written first the first
// element of that member (startObjs: the first element of an array at the start)
#include <new>
struct T { int a[2]; int c; };
int main() {
  void* p = operator new(sizeof(T));
  int* q = static_cast<int*>(p);
  *q = 4;
  T* t = static_cast<T*>(p);
  t->c = 3;
  t->a[1] = 2;
  int r = t->a[0] + t->a[1] + t->c;
  operator delete(p);
  return r - 9;
}
