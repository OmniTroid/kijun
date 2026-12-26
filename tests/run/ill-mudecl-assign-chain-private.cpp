// expect: ill-formed
// [namespace.udecl]/14, [class.access.general]/4: E's using-declarator names D's assignment operators and,
// through D's private using-declarator, B::operator=(int), which is not accessible at E's using-declarator
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
class D : public B { using B::operator=; };
class E : public D { public: using D::operator=; };
int main() { return 0; }
