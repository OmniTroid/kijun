// expect: exit 0
// [dcl.ambig.res]/1's example: `S v(int(a));` declares a function (redundant parentheses around the parameter name,
// [dcl.fct]/3), `S x((int(a)));`, `S y((int)a);` and `S z = int(a);` declare objects
struct S { int v; S(int x) : v(x) {} };
int foo(double a) {
  S v(int(a));                  // function declaration
  S x((int(a)));                // object declaration
  S y((int)a);                  // object declaration
  S z = int(a);                 // object declaration
  return v(x.v).v + y.v + z.v;
}
S v(int k) { return S(k * 10); }
int main() { return foo(2.5) == 24 ? 0 : 1; }
