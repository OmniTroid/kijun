// expect: exit 0
// [intro.object]/2, /13, /16 (S76; a false report of undefined behavior since S70): a pseudo-destructor call ended p.b's lifetime; the
// int implicit object creation creates in its storage for the write is p.b ([intro.object]/2: a member subobject's storage, of its type,
// p within its lifetime), so p.b names it and p stays within its lifetime
#include <new>
using I = int;
struct P { int a; int b; };
int main() {
  P p{1, 2};
  p.b.~I();
  int* q = static_cast<int*>(operator new(sizeof(int), &p.b));
  *q = 3;
  return p.a + p.b - 4;
}
