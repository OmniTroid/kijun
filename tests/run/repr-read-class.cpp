// expect: exit 52
// [basic.lval]/11, [expr.static.cast]/12, [conv.lval]/3.4 (S80; MODEL.md 9.1's S80 [I]): an object of class type read through a
// glvalue of type unsigned char, which designates it (no unsigned char object is pointer-interconvertible with it): byte 0 of its
// object representation, that of its first member, 0x1234's low byte
struct S { short a; int b; };
int main() { S s{0x1234, 7}; return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
