// expect: exit 0
// [class.qual]/1: through the alias T of B, the search for B in B finds B's injected-class-name, so using T::B names
// B's constructors
struct B { int v; B(int x) : v(x) { } };
using T = B;
struct D : B { using T::B; };
int main() { D d(3); return d.v - 3; }
