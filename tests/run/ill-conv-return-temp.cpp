// expect: ill-formed
// [stmt.return]/6: a returned reference bound to the base class subobject of a temporary
struct B { int b = 0; }; struct D : B { }; const B& f() { return D(); } int main() { return f().b; }
