// expect: undefined
// [expr.dynamic.cast]/7 ([ub:expr.dynamic.cast.pointer.lifetime]'s example, S75): `bs + 1` points to no object, so a
// dynamic_cast to its own class ([expr.dynamic.cast]/3) is undefined
struct B { virtual ~B() {} };
int main() {
  B bs[1];
  B* dp = dynamic_cast<B*>(bs + 1);
  return dp ? 0 : 1;
}
