// expect: ill-formed
// [dcl.init.general]/15: an array is not initialized from an expression
int main() { int a[2] = {1, 2}; int b[2] = a; return b[0]; }
