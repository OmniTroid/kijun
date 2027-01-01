// expect: exit 7
// [intro.object]/2, [basic.life]/9, [obj.lifetime]/5 (S84; S76's exact object, S77's past-the-end argument): the S created at &t.k + 1
// is t.s's storage exactly, which it transparently replaces; its padding is t.s's, zero (static storage duration)
#include <new>
struct S { char a; int b; };
struct T { int k; S s; };
T t{3, {1, 2}};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &t.k + 1));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&t) T{3, {1, 2}};
  return r;
}
