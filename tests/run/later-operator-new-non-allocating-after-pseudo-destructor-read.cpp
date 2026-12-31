// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [intro.object]/13, [basic.indet]/1 (S76; MODEL.md 9.1's S76 [I], docs/UNCLEAR.md): the int created in x's storage after the
// pseudo-destructor call is read before any write: its value would come from x's bytes by one reading and be indeterminate by another
// S80 (MODEL.md 9.1's S80 [I], docs/UNCLEAR.md): no rule gives the storage of an object whose lifetime ended its bytes' values; GCC 16's
// binary at -O2 reads 0 (exit 255), Clang 21's and GCC's at -O0 read 1, so the stop stays
#include <new>
using I = int;
int main() { int x = 1; x.~I(); int* q = static_cast<int*>(operator new(sizeof(int), &x)); return *q - 1; }
