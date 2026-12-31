// expect: exit 0
// [intro.object]/13, /16, [basic.life]/2 (S76; MODEL.md 9.1's S76 [I]): the write through float* on the result of the call on x's
// storage needs a float created there, which ends x's lifetime; the float's value before the write would come from x's bytes (or be
// indeterminate), which no operation reads: the program's value is written first, then read
#include <new>
int main() {
  int x = 1;
  float* f = static_cast<float*>(operator new(sizeof(float), &x));
  *f = 2.0f;
  return *f == 2.0f ? 0 : 1;
}
