// expect: exit 14
// [basic.scope.scope]/4: a class after a variable of its name in a namespace scope (before S31: not in the
// reference yet); the variable hides it ([basic.lookup.general]/4), `struct x` finds it
// ([basic.lookup.elab]/1) in a declaration, a parameter, a pointer, a cast and sizeof
int x = 4;
struct x { int v; };
int f(struct x p) { return p.v; }
int main() {
  struct x t{2};
  struct x* q = &t;
  return x + f(t) + (int)sizeof(struct x) + q->v + ((struct x*)q)->v;
}
