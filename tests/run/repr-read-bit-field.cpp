// expect: exit 5
// [basic.types.general]/2, [class.bit]/1, [basic.start.static]/2 (S81; DESIGN.md component 1: a bit-field from the least
// significant bit of its first byte; MODEL.md 9.1's S81 [I] on the padding of a constant-initialized object): byte 0 of a B with
// static storage duration holds a's three bits (5) and five padding bits, zero
struct B { unsigned a : 3; };
B b{5};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&b)); }
