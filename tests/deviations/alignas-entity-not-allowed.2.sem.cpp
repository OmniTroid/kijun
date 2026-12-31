// expect: ill-formed
// [dcl.align]/1: not to a typedef-name
alignas(8) typedef int T;
int main() { return 0; }
