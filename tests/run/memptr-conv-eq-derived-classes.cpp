// expect: exit 7
// [expr.eq]/5, [conv.mem]/2 (MODEL.md 14 [I]): converted to `int X::*` for `X : C1, C2`, `&C1::a` and
// `&C2::b` both refer to members of X, "as if" members of the derived class, so they are not of two
// classes neither a base class of the other: they compare unequal, as members of different subobjects.
// After casts to a base class X of C1 and of C2, with C2 derived from C1, values referring to C1::a and
// C2::b are of classes one a base class of the other, and unequal.
struct C1 { int a; };
struct C2 { int b; };
struct X : C1, C2 { };
struct Y { };
struct E1 : Y { int a; };
struct E2 : E1 { int b; };
int main() {
  int X::* p = &C1::a;
  int X::* q = &C2::b;
  int Y::* r = static_cast<int Y::*>(&E1::a);
  int Y::* s = static_cast<int Y::*>(&E2::b);
  int Y::* t = static_cast<int Y::*>(static_cast<int E2::*>(&E1::a));
  return (p != q) + (r != s) * 2 + (r == t) * 4;
}
