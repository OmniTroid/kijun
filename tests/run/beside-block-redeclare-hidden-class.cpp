// expect: exit 5
// [dcl.type.elab]/2, [basic.scope.scope]/4: in a block, `struct x;` after `int x` declares a class, which
// a later definition defines
int main() {
  int x = 3;
  struct x;
  struct x* p;
  struct x { int v; };
  struct x t{2};
  p = &t;
  return x + p->v;
}
