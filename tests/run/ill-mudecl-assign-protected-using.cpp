// expect: ill-formed
// [class.access.general]/4, [namespace.udecl]/16: D's using-declarator is protected, so B::operator=(int)
// selected through it cannot be named outside D's members and friends
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
struct D : B { protected: using B::operator=; };
int main() { D d; d = 3; return 0; }
