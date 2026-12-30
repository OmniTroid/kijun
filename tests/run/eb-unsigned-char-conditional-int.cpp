// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2's example `g`: `b ? d : 0` is erroneous behavior if b is true
int one = 1;
int main() { unsigned char c; unsigned char d = c; return one == 1 ? d : 0; }
