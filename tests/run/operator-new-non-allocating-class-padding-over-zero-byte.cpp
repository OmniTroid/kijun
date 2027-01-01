// expect: exit 7
// [obj.lifetime]/5, [intro.object]/13, [basic.indet]/1 (S84; MODEL.md 9.4's S84 [I], docs/UNCLEAR.md's [obj.lifetime]/5 entry; was
// later-, a stop since S81): an S created over an automatic array of unsigned char whose byte 1 is 0 has that byte as its padding ("the
// object representation of a is the contents of the storage prior to the call", reading (a) extended to padding bits), zero; the
// unsigned char created over it reads 0
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
