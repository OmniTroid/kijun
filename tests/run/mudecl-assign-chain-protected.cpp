// expect: exit 0
// [namespace.udecl]/14, /16, [class.access.base]/5: D's public using-declarator names the protected
// B::operator=(int), accessible there; E's names it through D's, public, and e = 3 selects it, access
// applied to E's using-declarator
class B { public: int v = 0; protected: B& operator=(int x) { v = x; return *this; } };
class D : public B { public: using B::operator=; };
class E : public D { public: using D::operator=; };
int main() { E e; e = 3; D d; d = 4; return e.v + d.v == 7 ? 0 : 1; }
