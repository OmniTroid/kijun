// expect: exit 81
// [dcl.ambig.res]/2, [basic.scope.hiding]/1: `sizeof(T)` is the size of the type, and of the variable
// once a block-scope variable hides the typedef-name
typedef long T;
int main() {
  int a = sizeof(T);
  char T = 1;
  return a * 10 + sizeof(T);
}
