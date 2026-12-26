// expect: ill-formed
// [namespace.udecl]/8: an enumerator named twice (the parser's check, unchanged)
struct A { enum { e }; };
struct D : A { using A::e; using A::e; };
int main() { return 0; }
