// expect: exit 0
// [basic.lval]/11, [conv.lval]/3.4, [basic.fundamental]/12 (S80; MODEL.md 9.1's S80 [I], docs/UNCLEAR.md): a float read through a
// glvalue of type unsigned char: byte 0 of its object representation, the binary32 encoding of 1.5f (0x3fc00000) little-endian
int main() { float f = 1.5f; return *static_cast<unsigned char*>(static_cast<void*>(&f)); }
