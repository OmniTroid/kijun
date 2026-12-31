// expect: ill-formed
// [dcl.align]/1: not to the variable of an exception-declaration
int main() { try { } catch (alignas(8) int x) { } return 0; }
