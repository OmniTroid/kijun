// expect: ill-formed
// [dcl.stc]/1: no typedef specifier beside a storage-class-specifier
static typedef int T;
int main() { return 0; }
