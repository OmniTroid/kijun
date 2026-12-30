// expect: undefined
// [basic.indet]/2: the indeterminate value a function returning unsigned char returns (MODEL.md 9.1's S72 [I]) promoted for `+`
unsigned char* c = new unsigned char;
unsigned char f() { return *c; }
int main() { int r = f() + 1; delete c; return r; }
