// expect: exit 52
// [basic.scope.pdecl]/1, [basic.lookup.general]/2: a use before the declaration in the block finds
// the variable of the enclosing scope
int x = 5;
int main() {
  int r = x;
  int x = 2;
  return r * 10 + x;
}
