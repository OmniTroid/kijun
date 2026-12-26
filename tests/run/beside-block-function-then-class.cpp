// expect: exit 2
// [basic.scope.scope]/4: in a block, a class after a function declaration of its name
int main() {
  int g();
  struct g { int v; };
  struct g t{2};
  return t.v;
}
