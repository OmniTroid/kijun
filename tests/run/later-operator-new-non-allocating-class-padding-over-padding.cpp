// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [obj.lifetime]/5, [intro.object]/13, [basic.start.static]/2 (S83; docs/UNCLEAR.md's [obj.lifetime]/5 entry): an S created over a
// static Q of the same layout, whose padding is zero (S81's [I]), has Q's padding bytes as its own, zero by reading (a); the machine
// does not carry them to the created object yet: a stop
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
Q w{1, 2};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&w) Q{1, 2};
  return r;
}
