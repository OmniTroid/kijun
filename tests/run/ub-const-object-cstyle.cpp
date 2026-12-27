// expect: undefined
// [dcl.type.cv]/4: a modification of a const object through a cast in C-style notation, a const_cast ([expr.cast]/4)
const int c = 3;
int main() { *(int*)&c = 1; return 0; }
