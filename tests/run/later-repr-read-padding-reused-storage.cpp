// expect: not in the reference yet: a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (padding, or a byte no scalar object within its lifetime occupies) is not in the reference yet
// [basic.indet]/1, [basic.life]/2 (S81; MODEL.md 9.1's S81 [I], docs/UNCLEAR.md): the padding of an object a placement new-expression
// created in storage it reuses: the storage is not obtained, so [basic.indet]/1 gives no initial value, and its bytes were the old
// object's (S80's not-decided question on the storage of an ended object)
#include <new>
struct E { };
E e;
int main() { new (&e) E; return *static_cast<unsigned char*>(static_cast<void*>(&e)); }
