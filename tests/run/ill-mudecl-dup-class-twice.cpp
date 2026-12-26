// expect: ill-formed
// [namespace.udecl]/8: a member class named twice (the parser's check, unchanged)
struct A { struct x {}; };
struct D : A { using A::x; using A::x; };
int main() { return 0; }
