// expect: ill-formed
// [dcl.init.ref]/5.4 (S90): an rvalue reference does not bind an lvalue bit-field of a reference-related type
struct S { int b : 3; }; int main() { S s{2}; int&& r = s.b; return r; }
