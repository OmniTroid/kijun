// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [obj.lifetime]/5, [basic.life]/2 (S84; docs/UNCLEAR.md's ended-storage entry, not decided): an S created where an S whose lifetime an
// explicit destructor call ended is (S76's exact object, which it transparently replaces): its padding would be the old object's
// storage, whose bytes the draft does not settle after the end of its lifetime, so not known: a stop (Clang and GCC read 0)
#include <new>
struct S { char a; int b; };
S w{1, 2};
int main() {
  w.~S();
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&w) S{1, 2};
  return r;
}
