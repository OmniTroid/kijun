// expect: ill-formed
// [dcl.stc]/1, /4: static on a class declaration without declarators
static struct S {};
int main() { return 0; }
