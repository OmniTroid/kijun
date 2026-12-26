// expect: ill-formed
// [namespace.udecl]/8: a declaration named by two using-declarators that inhabit the same class scope
struct B { B& operator=(int) { return *this; } };
struct D : B { using B::operator=; using B::operator=; };
int main() { return 0; }
