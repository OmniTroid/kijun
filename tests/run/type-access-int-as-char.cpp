// expect: exit 0
// [basic.lval]/11, [conv.lval]/3.4 (CWG2901) (S70: a stop; S80): an int read through a glvalue of type char: the value of char congruent
// to 257, byte 0 of its representation
int main() { int x = 257; return *static_cast<char*>(static_cast<void*>(&x)) == 1 ? 0 : 1; }
