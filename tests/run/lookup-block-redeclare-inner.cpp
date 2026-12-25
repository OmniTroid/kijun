// expect: exit 7
// [basic.scope.block]/2, [basic.scope.hiding]/1: an inner block may declare a variable named like a
// class of the outer block, which is found again after the inner block
int main() {
  struct K { int v = 2; };
  int r = 0;
  { int K = 5; r = K; }
  K k;
  return r + k.v;
}
