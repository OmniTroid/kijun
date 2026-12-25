// expect: not in the reference yet
// [dcl.mptr]: a pointer to member function
struct S { int f() { return 2; } };
int main() { int (S::*p)() = &S::f; S s; return (s.*p)(); }
