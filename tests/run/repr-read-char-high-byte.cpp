// expect: exit 0
// [basic.lval]/11, [conv.lval]/3.4, [basic.fundamental]/7 (S80): an int whose byte 0 is above 127 read through char, which is signed
// (DESIGN.md component 1): the value of char congruent to 240, -16
int main() { int x = 0xf0; char c = *static_cast<char*>(static_cast<void*>(&x)); return c == -16 ? 0 : 1; }
