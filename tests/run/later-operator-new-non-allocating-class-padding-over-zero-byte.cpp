// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [obj.lifetime]/5, [intro.object]/13, [basic.indet]/1 (S83; MODEL.md 9.4's S81 [D], docs/UNCLEAR.md's [obj.lifetime]/5 entry): an S
// created over an automatic array of unsigned char whose byte 1 is 0 has that byte as its padding ("the object representation of a is
// the contents of the storage prior to the call", S81's reading (a)), zero; the machine does not give a created class's own padding
// the storage's contents yet, so the unsigned char created over it is not known: a stop (first in CLAUDE.md's Next)
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
