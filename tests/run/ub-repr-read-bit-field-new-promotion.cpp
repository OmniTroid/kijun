// expect: undefined: use of an indeterminate value of unsigned char type other than to initialize or assign an object of that type, as the second or third operand of a conditional, the right operand of a comma, the operand of a cast to that type or a discarded-value expression [basic.indet]/2
// [basic.indet]/2 (S81): the indeterminate byte of repr-read-bit-field-new-char through unsigned char, carried by the return value
// and undefined at its promotion to int
struct B { unsigned a : 3; };
static unsigned char rd(const void* p) { return *static_cast<const unsigned char*>(p); }
int main() { B* p = new B{5}; int r = rd(p); delete p; return r; }
