// expect: exit 0
// [special]/7, [class.default.ctor]/2, [class.copy.ctor]/10, [class.dtor]/7: an abstract class's
// defaulted default constructor, copy constructor and destructor are not deleted by a virtual base
// class whose default constructor, copy constructor or destructor is deleted, V not being a potentially
// constructed subobject of it; its user-provided destructor does not destroy V ([class.dtor]/13).
struct V { V() = delete; V(int) { } int v = 7; };
struct A : virtual V { virtual int f() = 0; };
struct D : A { D() : V(1) { } int f() override { return v; } };
struct W { W() { } W(const W&) = delete; int w = 1; };
struct B : virtual W { virtual int f() = 0; };
struct E : B { E() { } E(const E& o) : W(), B(o) { } int f() override { return w; } };
struct X { ~X() = delete; };
struct C : virtual X { virtual void f() = 0; ~C() { } };
int main() { D d; E e; E e2(e); return d.f() + e2.f() - 8; }
