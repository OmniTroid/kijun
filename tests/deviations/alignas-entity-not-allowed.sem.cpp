// expect: ill-formed
// [dcl.align]/1: not to a function
alignas(8) int f() { return 0; }
int main() { return f(); }
