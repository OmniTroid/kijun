// expect: exit 12
// [conv.mem]/2 in a member function of the derived class, a complete-class context
// ([class.mem.general]/8) where D is complete: `&B::x` converts to `int D::*`, applied to `*this`; a
// cast of `&D::y` to `int B::*` applied to the object's B subobject
struct B { int x; };
struct D : B {
  int y;
  int f() {
    int D::* p = &B::x;
    this->*p = 5;
    int B::* q = static_cast<int B::*>(&D::y);
    B& b = *this;
    b.*q = 7;
    return x + y;
  }
};
int main() { D d{}; return d.f(); }
