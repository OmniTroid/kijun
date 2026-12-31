// expect: undefined
// [basic.life]/2, /8 (S76): after the float created over the first int of the array implicit object creation chose at the start of
// storage operator new returned, an access through int* to that start is to the int whose lifetime ended (S68 reads the start as it)
#include <new>
int main() {
  void* s = operator new(8);
  *static_cast<int*>(s) = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), s));
  *f = 2.0f;
  int r = *static_cast<int*>(s);
  operator delete(s);
  return r;
}
