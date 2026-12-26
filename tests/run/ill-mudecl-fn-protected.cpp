// expect: ill-formed
// [class.protected]/1, [namespace.udecl]/16: B::f named by D's protected using-declarator is a protected
// member of D as named there; in E's member function the object expression is a D, not an E
class B { public: int f() { return 1; } };
class D : public B { protected: using B::f; };
class E : public D {
public:
  int h(D& d) { return d.f(); }
};
int main() { E e; return e.h(e); }
