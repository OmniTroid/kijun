// expect: exit 42
// [class.base.init]/15: members are initialized in declaration order, so a member's constructor may use
// an earlier member, whose construction is complete, through a pointer to it, and the base class
// subobjects' (MODEL.md 9.1)
struct A { int a; A(int x) : a(x) {} int get() { return a; } };
struct M { int m; M(A* p) : m(p->get() * 2) {} };
struct B { int b; B(int x) : b(x) {} };
struct D : B { A first; M second; D() : B(1), first(20), second(&first) { second.m = second.m + b + first.get() - 19; } };
int main() { D d; return d.second.m; }
