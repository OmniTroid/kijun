// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [obj.lifetime]/5, [basic.types.general]/2 (S84): the padding of an S created over a P is P's pointer's bytes, whose representation
// the machine does not model (provenance, build order step 4): not known, a stop
#include <new>
struct P { int* p; long q; };
struct S { char a; long b; };
int g;
P pp{&g, 2};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &pp));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p == 0 ? 7 : 8;
  new (&pp) P{&g, 2};
  return r;
}
