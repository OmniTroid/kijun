// expect: ill-formed
// [dcl.stc]/1: at most one storage-class-specifier
static static int x;
int main() { return 0; }
