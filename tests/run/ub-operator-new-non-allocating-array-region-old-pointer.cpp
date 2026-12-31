// expect: undefined
// [basic.life]/2, /8 (S76): after the float created over the int a placement new-expression created, an access through the old
// pointer to the int is to an object whose lifetime ended, under every set of implicitly created objects giving the write through
// the float defined behavior
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* q = new (b) int(1);
  float* f = static_cast<float*>(operator new(sizeof(float), q));
  *f = 1.5f;
  int r = *q;
  delete[] b;
  return r;
}
