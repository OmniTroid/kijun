// expect: exit 0
// [intro.object]/13, /16, [basic.life]/9, /10 (S76; a false report of undefined behavior since S70): a pseudo-destructor call ended
// x's lifetime, so the empty set leaves the write through the result undefined, while an int implicit object creation creates in
// x's storage gives it defined behavior: x was transparently replaceable by it, so x names the new int
#include <new>
using I = int;
int main() {
  int x = 1;
  x.~I();
  int* q = static_cast<int*>(operator new(sizeof(int), &x));
  *q = 3;
  return x - 3;
}
