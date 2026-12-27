// expect: ill-formed
// [dcl.inline]/1: the inline specifier shall not appear on a block scope declaration
int main() { inline int f(); return 0; }
