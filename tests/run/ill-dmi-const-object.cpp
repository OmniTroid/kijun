// expect: ill-formed
// [dcl.init.general]/7: a const object of a class with a member that has no default member initializer
struct S { int a = 1; int b; }; int main() { const S s; return s.a; }
