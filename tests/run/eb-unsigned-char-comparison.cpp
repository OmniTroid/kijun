// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2's example `g`: `c == d`, both integral promotions have erroneous behavior
int main() { unsigned char c; unsigned char d = c; return c == d; }
