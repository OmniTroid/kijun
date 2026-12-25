// expect: ill-formed
// [dcl.ref]/5: no arrays of references
int main() { int x = 0; int& a[1] = {x}; return x; }
