// expect: undefined
// [basic.lval]/11, [basic.fundamental]/2, /7 (S70, MODEL.md 9.1's S70 [I], docs/UNCLEAR.md; before, the value was read): char is
// neither a signed nor an unsigned integer type, so no type corresponds to it (/2 defines "corresponding" for the signed and unsigned
// integer types only), and signed char is not char or unsigned char: a char is not type-accessible through signed char by the letter
int main() { char c = 5; return *static_cast<signed char*>(static_cast<void*>(&c)) == 5 ? 0 : 1; }
