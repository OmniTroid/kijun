// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [intro.object]/13, [obj.lifetime]/5, DESIGN.md component 1's S80 entry (S85): an unsigned char created over byte 0 of a
// polymorphic object, a byte of its record of the dynamic type, whose value the policy does not model. Before S85 the record's bytes
// were read as padding, so the created object's value was erroneous: a false report
#include <new>
struct P { int k; P() : k(1) {} virtual int f() const { return k; } };
int main() { P p; unsigned char* q = static_cast<unsigned char*>(operator new(1, &p)); int r = *q == 0 ? 7 : 8; new (&p) P; return r; }
