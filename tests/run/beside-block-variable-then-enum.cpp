// expect: exit 4
// [basic.scope.scope]/4: in a block, an enumeration after a variable of its name (before S31:
// "redeclaration of 'E'"); the variable hides it ([basic.lookup.general]/4)
int main() {
  int E = 3;
  enum E { a, b };
  enum E e = b;
  return E + e;
}
