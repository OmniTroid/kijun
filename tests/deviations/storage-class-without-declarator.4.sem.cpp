// expect: ill-formed
// [dcl.stc]/1, /4: static on a class declaration without declarators in a block
int main() { static struct S { int x; }; return 0; }
