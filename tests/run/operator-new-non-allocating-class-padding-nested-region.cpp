// expect: exit 7
// [obj.lifetime]/5, [intro.object]/3 (S84; familyPadAt): an S created in the storage of a static array of unsigned char beside an int a
// placement new-expression created in its first bytes: the padding is the array's bytes there, zero
#include <new>
struct S { char a; int b; };
alignas(8) unsigned char buf[16];
int main() {
  buf[8] = 1; buf[12] = 2;
  new (buf) int(3);
  S* q = static_cast<S*>(operator new(sizeof(S), buf + 8));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
