// expect: ill-formed
// [class.qual]/1, [namespace.udecl]/1: the search for T in B finds nothing, T being an alias of B and not a member
// of it; only a dependent terminal name names a constructor by being the terminal name of the
// nested-name-specifier
struct B { int v; B(int x) : v(x) { } };
using T = B;
struct D : B { using T::T; };
int main() { D d(3); return d.v - 3; }
