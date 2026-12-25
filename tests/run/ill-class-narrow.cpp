// expect: ill-formed
// [dcl.init.list]/7: narrowing in aggregate initialization
struct S { char c; }; int main() { S s = {300}; return s.c; }
