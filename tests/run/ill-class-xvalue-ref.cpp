// expect: ill-formed
// [dcl.init.ref]/5: a reference to non-const binds to an lvalue
struct S { int x; }; S f() { return {1}; } int main() { int& r = f().x; return r; }
