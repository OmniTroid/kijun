// expect: ill-formed
// [namespace.udecl]/14: every declaration a using-declarator names shall be accessible; B::operator=(int) is
// private and D declares no operator=(int) to hide it (/11)
class B { B& operator=(int) { return *this; } public: int v = 0; };
class D : public B { public: using B::operator=; };
int main() { D d; return d.v; }
