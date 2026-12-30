// expect: erroneous: use of an erroneous value of unsigned char type [basic.indet]/2
// [basic.indet]/2: the erroneous value a function returning unsigned char returns (MODEL.md 9.1's S72 [I]) promoted for `+`
// (before S72, erroneous behavior at the return statement)
unsigned char f() { unsigned char c; return c; }
int main() { return f() + 1; }
