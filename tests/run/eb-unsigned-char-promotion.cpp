// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2's example `g`: `unsigned char d = c;` has no erroneous behavior, `int e = d;` has
int main() { unsigned char c; unsigned char d = c; int e = d; return e; }
