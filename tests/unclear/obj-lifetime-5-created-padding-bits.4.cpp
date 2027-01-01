// Probe of docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3 entry (S84; as obj-lifetime-5-created-padding.2.cpp): the padding byte
// over a byte 5. Same commands. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 12 everywhere. kijun: exit 12 (Repr.Pad.byte).
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 5, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
