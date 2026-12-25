// expect: ill-formed
// [class.protected]/1: forming a pointer to a protected member, the nested-name-specifier designates the derived class
struct B { protected: int i = 1; }; struct D : B { int B::* f() { return &B::i; } }; int main() { D d; return d.*d.f(); }
