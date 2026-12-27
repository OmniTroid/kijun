// expect: undefined
// [dcl.type.cv]/4: a modification of a const object through a cast in functional notation, a const_cast ([expr.type.conv]/2)
typedef int* P;
int main() { const int c = 3; *P(&c) = 1; return 0; }
