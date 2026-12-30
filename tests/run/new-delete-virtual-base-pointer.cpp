// expect: exit 5
// [expr.delete]/3 (S63): the static type B is a base class of the dynamic type D and has a virtual destructor
struct B { int b = 0; virtual ~B() {} };
struct D : B { int d = 5; };
int main() { D* d = new D; int r = d->d; B* b = d; delete b; return r; }
