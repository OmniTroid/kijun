// expect: exit 0
// [intro.object]/13, [basic.life]/2, [basic.indet]/1 (S76): a float written through the result of the call at an int a placement
// new-expression created without an initializer (its value indeterminate) needs a float created over it, which ends the int's
// lifetime; the float, its value indeterminate until the write, is read
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* q = new (b) int;
  float* f = static_cast<float*>(operator new(sizeof(float), q));
  *f = 1.5f;
  float v = *f;
  delete[] b;
  return v == 1.5f ? 0 : 1;
}
