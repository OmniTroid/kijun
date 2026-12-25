// expect: exit 7
// [expr.assign]/8: `x = {3, 4}` initializes the parameter of the operator function from the list:
// a reference to const P binds a temporary aggregate-initialized from it ([over.ics.list]/9, /8);
// operator=(int) is not viable for two elements.
struct P { int a, b; };
struct X {
  int k = 0;
  X& operator=(int v) { k = v; return *this; }
  X& operator=(const P& p) { k = p.a + p.b; return *this; }
};
int main() { X x; x = {3, 4}; return x.k; }
