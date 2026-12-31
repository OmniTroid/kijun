// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.types.general]/2, [class.bit]/1, [basic.indet]/1 (S81; MODEL.md 9.1's S81 [D] and [I]; before S81 a stop): byte 0 of an
// automatic B holds a's three bits (5) and five padding bits, which keep the erroneous values the storage had when it was obtained
// (aggregate initialization initializes no padding, [dcl.init.aggr]); [basic.indet]/1's rule makes the byte's value erroneous, so
// its read as an operand of == is erroneous behavior ([basic.indet]/2). GCC 16 -O0 returns 1 (the bits hold 205), Clang 21 0.
struct B { unsigned a : 3; };
int main() { B b{5}; return *static_cast<unsigned char*>(static_cast<void*>(&b)) == 5 ? 0 : 1; }
