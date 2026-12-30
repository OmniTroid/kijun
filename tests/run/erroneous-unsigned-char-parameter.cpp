// expect: exit 0
// [basic.indet]/2, [expr.call]/7: a parameter of unsigned char type initialized from an erroneous value, and a function
// returning one (MODEL.md 9.1's S72 [I] on [stmt.return]/2)
int k;
void h(unsigned char c) { unsigned char d = c; (void)d; k = 4; }
unsigned char g() { unsigned char c; return c; }
int main() { unsigned char c; h(c); unsigned char d = g(); d = g(); (void)d; return k - 4; }
