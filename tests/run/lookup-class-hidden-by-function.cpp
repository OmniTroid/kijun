// expect: exit 41
// [basic.scope.hiding]/2: a function hides a class of the same name declared before it in the same
// scope; the elaborated-type-specifier finds the class ([basic.lookup.elab]/1)
struct B { int v = 1; };
int B() { return 4; }
int main() {
  struct B b;
  return B() * 10 + b.v;
}
