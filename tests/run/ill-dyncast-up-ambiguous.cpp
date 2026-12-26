// expect: ill-formed
// [expr.dynamic.cast]/4: a cast to an ambiguous base class is ill-formed, even of a polymorphic class
struct A { virtual void f() {} };
struct B : A { }; struct C : A { };
struct D : B, C { };
int main() { D d; A* p = dynamic_cast<A*>(&d); return p != nullptr; }
