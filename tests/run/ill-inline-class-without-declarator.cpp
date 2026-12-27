// expect: ill-formed
// [dcl.inline]/1: inline on a class definition that declares no variable
inline struct S { int a; };
int main() { return 0; }
