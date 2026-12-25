// expect: exit 8
// [class.pre]/2, [class.member.lookup]/4: the injected-class-name of the base class is a member found in
// the derived class's scope
struct A { int v = 4; };
struct B : A { int g() { A a; A* p = this; return a.v + p->v; } };
int main() { B b; return b.g(); }
