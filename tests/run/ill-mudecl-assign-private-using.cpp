// expect: ill-formed
// [class.access.general]/4, [namespace.udecl]/16: access control is applied to the using-declarator, private
// in D, through which d = 3 selects B::operator=(int)
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
class D : public B { using B::operator=; };
int main() { D d; d = 3; return 0; }
