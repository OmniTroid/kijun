// expect: ill-formed
// [basic.scope.scope]/3, /4: `f()` and `f() &&` have corresponding object parameters (exactly one has
// no ref-qualifier and both are X after removing references), so they correspond and the member is
// declared twice ([class.mem.general]/8).
struct X {
  int f();
  int f() &&;
};
int main() { return 0; }
