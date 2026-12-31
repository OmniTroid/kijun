// expect: exit 1
// [basic.lval]/11, [conv.lval]/3.4 (S80; MODEL.md 9.1's S80 [I]): byte 0 of the binary64 encoding of the double after 1.0
// (0x3ff0000000000001), little-endian (DESIGN.md component 1)
int main() { double d = 1.0000000000000002; return *static_cast<unsigned char*>(static_cast<void*>(&d)); }
