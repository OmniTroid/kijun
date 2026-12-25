// expect: exit 16
// [basic.scope.hiding]/1, /2: a block-scope variable hides an enumeration and an enumerator;
// `enum E` finds the enumeration ([basic.lookup.elab]/1)
enum E { e1 = 2, e2 };
int main() {
  int E = 3;
  enum E x = e2;
  int e1 = 10;
  return E + x + e1;
}
