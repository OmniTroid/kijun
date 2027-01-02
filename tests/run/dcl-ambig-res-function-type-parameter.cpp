// expect: exit 0
// [dcl.ambig.res]/1's example (S93; before, a stop): `S w(int());` declares a function whose parameter has the function
// type `int()`, adjusted to a pointer to function ([dcl.fct]/5)
struct S { int v; S(int x) : v(x) {} };
int main() { S w(int()); return 0; }
