// expect: exit 3
// [basic.scope.scope]/4: in a block, a class after a variable of its name (before S31: not in the
// reference yet); the variable hides it
int main() {
  int s = 0;
  struct s { int v; };
  struct s t{3};
  return t.v + s;
}
