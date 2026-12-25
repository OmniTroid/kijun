// expect: exit 0
// [class.mi]/3: a class can be a direct and an indirect base class, and an indirect base class more
// than once; /4, /5: each occurrence of a non-virtual base class is a distinct subobject, which
// explicit qualification selects (`A::next = B::next`, `c.A::next`)
class L { public: int next; };
class A : public L { };
class B : public L { };
class C : public A, public B { public: void f(); };
class D : public A, public L { public: void f(); };
void C::f() { A::next = B::next; }
void D::f() { A::next = 5; }
int main() {
  C c;
  c.A::next = 1;
  c.B::next = 2;
  c.f();
  if (c.A::next != 2 || c.B::next != 2) return 1;
  c.B::next = 3;
  if (c.A::next != 2) return 2;
  A* pa = &c;
  B* pb = &c;
  if (pa->next != 2 || pb->next != 3) return 3;
  D d;
  d.f();
  return d.A::next - 5;
}
