// expect: exit 7
// [class.base.init]/9: an anonymous union member without a mem-initializer and whose members have no
// default member initializer is not initialized: no member is active ("no initialization is
// performed"); [class.union.general]/5: the assignment `b = 7` in the constructor's body, whose left
// operand names the union member `b` (`this->b`, [class.mfct.non.static]/2), begins its lifetime
struct S {
  union { int a; char b; };
  S() { b = 7; }
};
int main() { S s; return s.b; }
