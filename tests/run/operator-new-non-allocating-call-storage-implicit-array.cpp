// expect: exit 0
// [intro.object]/13, /16, [basic.life]/2 (S76): the write through int* chose an array of int at the start of storage operator new
// returned (S68); the write through float* on the result of the call at that start needs a float created over the first int, which
// ends its lifetime and the array's; the float is written first, then read
#include <new>
int main() {
  void* s = operator new(8);
  *static_cast<int*>(s) = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), s));
  *f = 2.0f;
  bool ok = *f == 2.0f;
  operator delete(s);
  return ok ? 0 : 1;
}
