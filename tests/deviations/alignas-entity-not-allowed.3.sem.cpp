// expect: ill-formed
// [dcl.align]/1, [dcl.pre]/1: not to the typedef-name of an alias-declaration
using T alignas(8) = int;
int main() { return 0; }
