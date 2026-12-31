// expect: exit 7
// [intro.object]/13, [obj.lifetime]/5 (S81): an unsigned char created over byte 1 of a static S, its padding (zero), through the
// pointer past the end of its first member; S recreated before termination
#include <new>
struct S { char a; int b; };
S s{1, 2};
int main() {
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &s.a + 1));
  int r = *p + 7;
  new (&s) S{1, 2};
  return r;
}
