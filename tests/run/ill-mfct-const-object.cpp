// expect: ill-formed
// [over.match.funcs.general]/4: a non-const member function called for a const object
struct S { int m; void f() {} }; int main() { const S s{}; s.f(); }
