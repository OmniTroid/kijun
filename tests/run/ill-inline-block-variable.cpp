// expect: ill-formed
// [dcl.inline]/1: inline on a block scope declaration
int main() { inline int x = 1; return x; }
