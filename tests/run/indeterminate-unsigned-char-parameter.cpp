// expect: exit 0
// [basic.indet]/2, [expr.call]/7: a parameter of unsigned char type is initialized by the argument's indeterminate value, and
// initializes a local in turn
int k;
void h(unsigned char c) { unsigned char d = c; (void)d; k = 4; }
int main() { unsigned char* p = new unsigned char; h(*p); delete p; return k - 4; }
