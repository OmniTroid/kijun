// expect: exit 6
// [class.base.init]/2: lookup for the mem-initializer-id B ignores the constructor's parameter scope,
// so it finds the injected-class-name of the base class B in the scope of D; the argument B is the
// parameter
struct B { int v; B(int x) : v(x) {} };
struct D : B { D(int B) : B(B) {} };
int main() { D d(6); return d.v; }
