// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created in storage whose bytes had values, with no value written since, whose value would come from that storage's object representation ([intro.object]/13, [basic.types.general]/4; build order step 4) or be indeterminate, is not in the reference yet
// [intro.object]/13, [basic.indet]/1 (S76; MODEL.md 9.1's S76 [I], docs/UNCLEAR.md): the int created in x's storage after the
// pseudo-destructor call is read before any write: its value would come from x's bytes by one reading and be indeterminate by another
#include <new>
using I = int;
int main() { int x = 1; x.~I(); int* q = static_cast<int*>(operator new(sizeof(int), &x)); return *q - 1; }
