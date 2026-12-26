// expect: exit 4
// [basic.scope.scope]/4: in a block, an enumeration after a function declaration of its name, and a
// function declaration after an enumeration
int g() { return 3; }
int main() {
  int g();
  enum g { a, b };
  enum h { c };
  int h();
  enum g e = b;
  enum h f = c;
  return g() + e + f;
}
