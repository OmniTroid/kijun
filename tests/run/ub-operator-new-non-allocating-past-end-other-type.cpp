// expect: undefined
// [basic.life]/2, /8 (S77): the float implicitly created in the region at the address past the end of `p.a` (the write through
// `q` needs it) reuses the storage of `p.b`, an int, whose lifetime ends; the float is of another type, so `p.b` does not designate
// it ([basic.life]/9, /10) and reading `p.b` is undefined
#include <new>
struct P { int a; int b; };
int main() {
  P p{1, 2};
  float* q = static_cast<float*>(operator new(sizeof(float), &p.a + 1));
  *q = 5.0f;
  return p.b;
}
