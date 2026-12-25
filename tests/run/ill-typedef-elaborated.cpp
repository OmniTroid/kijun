// expect: ill-formed
// [dcl.type.elab]/6: a typedef-name in an elaborated-type-specifier
struct S { }; typedef S T; struct T* p; int main() { return 0; }
