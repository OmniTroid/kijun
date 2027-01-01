// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [obj.lifetime]/5, [intro.object]/13 (S83; docs/UNCLEAR.md's [obj.lifetime]/5 entry): the padding byte 1 of an S created over an
// array of unsigned char whose byte 1 is 5 holds 5 by S81's reading (a) (Clang and GCC read 5), which the padding state (zero,
// erroneous, indeterminate, not known) cannot say: a stop
#include <new>
struct S { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 5, 0, 0, 2, 0, 0, 0};
  S* q = static_cast<S*>(operator new(sizeof(S), &buf));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
