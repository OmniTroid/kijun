// expect: undefined
// [basic.life]/12, [intro.object]/13 (S76): the write through float* needs a float created within the storage of the const complete
// object c of automatic storage duration, which every set of implicitly created objects that would give it defined behavior does
#include <new>
int main() {
  const int c = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), const_cast<int*>(&c)));
  *f = 2.0f;
  return 0;
}
