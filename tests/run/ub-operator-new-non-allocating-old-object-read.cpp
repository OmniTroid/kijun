// expect: undefined
// [basic.life]/2, /8, /10 (S76): the float created over x for the write through the result ends x's lifetime; x names the old object
// (no object of its type was created in its storage again, [basic.life]/10), so reading it is undefined under every set of implicitly
// created objects that gives the write defined behavior
#include <new>
int main() {
  int x = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), &x));
  *f = 2.0f;
  return x;
}
