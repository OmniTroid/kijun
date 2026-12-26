// expect: exit 5
// [basic.scope.block]/2, [basic.scope.scope]/4: a class declared in a function body with the name of a
// parameter does not correspond to the parameter, so it does not potentially conflict with it
int f(int x) {
  struct x { int v; };
  struct x t{5};
  return t.v;
}
int main() { return f(5); }
