// expect: ill-formed
// [dcl.stc]/1: at most one storage-class-specifier
int main() { static static union { int a; }; return 0; }
