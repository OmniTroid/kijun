// expect: exit 1
// [basic.lval]/11, [conv.lval]/3.4 (CWG2901), [basic.fundamental]/3 (S70: a stop; S80): an int read through a glvalue of type unsigned
// char: the value of unsigned char congruent to 257, which is byte 0 of its object representation little-endian (DESIGN.md component 1)
int main() { int x = 257; return *static_cast<unsigned char*>(static_cast<void*>(&x)); }
