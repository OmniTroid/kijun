// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [intro.object]/13, [obj.lifetime]/5 (S81): a P created over the storage of an int whose lifetime a pseudo-destructor call ended:
// what that storage holds is not decided (S80, docs/UNCLEAR.md), so neither are the members' values
#include <new>
struct P { short a; short b; };
using I = int;
int main() { int i = 0x00030002; i.~I(); P* p = static_cast<P*>(operator new(sizeof(P), &i)); return p->a + 10 * p->b; }
