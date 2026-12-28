// expect: exit 3
// [expr.const.init]/2, /3, [conv.ptr]/3, [dcl.constexpr]/6: a constexpr pointer at block scope to the base class subobject
// of an automatic variable of the same function, by the implicit conversion (S50; since S46 called ill-formed, the
// conversion taken for undefined)
struct P { int b = 1; };
struct Q : P { int x = 3; };
int main() {
  constexpr Q lq{};
  constexpr const P* p = &lq;
  return p == &lq ? 3 : 0;
}
