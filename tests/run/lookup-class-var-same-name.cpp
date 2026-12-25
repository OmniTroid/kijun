// expect: exit 43
// [basic.scope.pdecl]/1, [basic.scope.hiding]/2: in `A A;` the class name is found before the
// declarator; afterwards the variable hides the class, which an elaborated-type-specifier still finds
// ([basic.lookup.elab]/1)
struct A { int v = 3; };
int main() {
  A A;
  A.v = 4;
  struct A b;
  return A.v * 10 + b.v;
}
