// expect: exit 0
// [basic.life]/2, [intro.memory]/3, [class.bit]/3 (S74): an unsigned char created past the end of s.c, in the byte two bit-fields share
// (one memory location): both bit-fields end, the later one, in the next byte, does not; the new object is a complete object (a
// bit-field has no address, so no object of its type has exactly that storage, [intro.object]/2); an S created at &s replaces s
#include <new>
struct S { unsigned char c[2]; unsigned short a : 4; unsigned short b : 4; unsigned short d : 8; };
int main() {
  S s{{1, 2}, 3, 4, 5};
  unsigned char* p = new (s.c + 2) unsigned char(7);
  int r = *p;
  new (&s) S{{1, 2}, 3, 4, 5};
  return r + s.a + s.b + s.d - 19;
}
