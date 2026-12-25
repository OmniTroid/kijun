// expect: exit 9
// [basic.scope.hiding]/1, [basic.lookup.unqual]/1: a block-scope variable hides a typedef-name, so
// `U * x` is a multiplication; after the block the typedef-name is found again and `U * p` declares
typedef int U;
int main() {
  int x = 3, r;
  { int U = 2; r = U * x; }
  U * p = &x;
  return r + *p;
}
