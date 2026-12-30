// expect: ill-formed
// [class.dtor]/14, [class.protected]/1 (S61): a protected destructor called explicitly in a member function of a derived
// class through a pointer to the base class: the object expression is not of the derived class
struct B { protected: ~B() {} };
struct D : B { void f(B* b); };
void D::f(B* b) { b->~B(); }
int main() { return 0; }
