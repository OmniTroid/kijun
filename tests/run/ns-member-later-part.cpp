// expect: exit 6
// [class.mfct]/2, [basic.scope.namespace]/1: a member function of a class of N defined in a later part
// of N, its names looked up in the class, then N
namespace N { int k = 2; struct C { int f(); int v = 4; }; }
namespace N { int C::f() { return v + k; } }
int main() { N::C c; return c.f(); }
