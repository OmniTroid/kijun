// expect: ill-formed
// [dcl.init.list]/3.1: designated initializers for a class that is not an aggregate
struct S { int a; S(int x) : a(x) {} }; int main() { S s = {.a = 1}; return s.a; }
