// expect: ill-formed
// [dcl.array]/3, [dcl.align]/1: after an array declarator, to the array type
int a[2] alignas(8);
int main() { return 0; }
