// expect: undefined
// [basic.indet]/2's example `f`: `b ? d : 0` converts d to int (/7.2's usual arithmetic conversions), undefined if b is true
int one = 1;
int f(bool b) { unsigned char* c = new unsigned char; unsigned char d = *c; delete c; return b ? d : 0; }
int main() { return f(one == 1); }
