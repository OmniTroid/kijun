// expect: ill-formed
// [dcl.stc]/1: at most one storage-class-specifier
static extern int x;
int main() { return 0; }
