// expect: undefined
// [basic.lval]/11 (S70; before, the value was read): an int read through a glvalue of an enumeration type whose underlying type
// is int: not similar, not a corresponding signed or unsigned type, not char or unsigned char
enum E : int { a = 1, b = 7 };
int main() { int i = 7; return *static_cast<E*>(static_cast<void*>(&i)) == b ? 0 : 1; }
