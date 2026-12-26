// expect: exit 5
// [basic.scope.scope]/4, [class.virtual]/2: a virtual function named like a member class; the call is
// virtual, `struct B::f` names the class
struct B { struct f { int v; }; virtual int f() { return 1; } };
struct D : B { int f() override { return 5; } };
int main() { D d; B& b = d; struct B::f t{0}; return b.f() + t.v; }
