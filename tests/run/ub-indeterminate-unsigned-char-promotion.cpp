// expect: undefined
// [basic.indet]/2's example `f`: `int e = d;` converts an indeterminate value of unsigned char type, which produces an
// indeterminate value: undefined behavior
int main() { unsigned char* c = new unsigned char; unsigned char d = *c; int e = d; delete c; return e; }
