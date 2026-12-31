// expect: ill-formed
// [dcl.ptr]/1, [dcl.align]/1: after a ptr-operator, to the pointer type
int* alignas(8) p;
int main() { return 0; }
