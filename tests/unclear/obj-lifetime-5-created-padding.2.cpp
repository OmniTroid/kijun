// Probe of docs/UNCLEAR.md (S83). Run as .1. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 12 at -O0 and -O2 (buf[1], 5, kept
// as the padding byte's value). kijun: a stop.
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 5, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
