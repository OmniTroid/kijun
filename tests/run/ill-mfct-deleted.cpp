// expect: ill-formed
// [dcl.fct.def.delete]/2: a call of a deleted member function
struct S { void f() = delete; }; int main() { S s; s.f(); return 0; }
