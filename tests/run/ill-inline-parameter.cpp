// expect: ill-formed
// [dcl.inline]/1: inline on the declaration of a function parameter
int f(inline int x) { return x; }
int main() { return f(1); }
