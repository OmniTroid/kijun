// expect: exit 21
// [basic.scope.hiding]/2: a variable declared after a class of the same name in the same scope hides
// it; `struct S` finds the class ([basic.lookup.elab]/1) and `sizeof(S)` is the variable's size
struct S { int a = 1, b = 2; };
int S = 7;
int main() {
  struct S s;
  return S + s.b + sizeof(S) + sizeof(struct S);
}
