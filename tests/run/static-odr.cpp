// expect: exit 9
// [basic.def.odr]/5: a const static data member initialized in its class and only read (the
// lvalue-to-rvalue conversion applied at once), or named in a discarded-value expression, is
// not odr-used, so it needs no definition ([class.static.data]/4); a non-static data member's
// static neighbor declared and never used needs none either.
struct K {
  static const int k = 4;
  static int never;
  int x;
};
int main() {
  K::k;
  int a = K::k + 1;
  int arr[4] = {};
  switch (4) { case K::k: arr[0] = 0; }
  return a + K::k + arr[0] + int(sizeof(K)) - 4;
}
