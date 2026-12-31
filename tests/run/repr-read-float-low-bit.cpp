// expect: exit 1
// [basic.lval]/11, [conv.lval]/3.4 (S80; MODEL.md 9.1's S80 [I]): byte 0 of 1.0000001f's encoding (0x3f800001), where congruence,
// defined for integers ([basic.fundamental]/3), gives no value
int main() { float f = 1.0000001f; return *static_cast<unsigned char*>(static_cast<void*>(&f)); }
