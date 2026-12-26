// expect: exit 0
// [class.access.base]/5, [namespace.udecl]/16: a protected using-declarator of D naming B::f is protected
// in D, so E's member functions call it, for an object of E ([class.protected]/1)
class B { public: int f() { return 1; } };
class D : public B { protected: using B::f; };
class E : public D {
public:
  int g() { return f() + this->f(); }
  int h(E& e) { return e.f(); }
};
int main() { E e; return e.g() == 2 && e.h(e) == 1 ? 0 : 1; }
