// expect: ill-formed
// [dcl.stc]/1, /4: static on an enumeration declaration without declarators
static enum E { e };
int main() { return 0; }
