// expect: ill-formed
// [dcl.type.elab]/7: struct or class for a class that is not a union
struct S { int a; }; union S* p; int main() { return 0; }
