// expect: undefined: a pointer to member converted to a class that neither contains its member nor is a base class of the class containing it, per subobject [conv.mem]/2
// [conv.mem]/2 read per subobject (MODEL.md 14 [I]): `&D0::m` cast to `int X::*` through L, for
// `D0 : L, R` with both derived from X, converted to `int R::*`: R is a base class of D0, but R's X is
// not the X subobject the value applies to, so no object makes the result usable (the Itanium offset
// selects garbage)
struct X { int x; };
struct L : X { };
struct R : X { };
struct D0 : L, R { int m; };
int main() {
  int X::* px = static_cast<int X::*>(static_cast<int L::*>(&D0::m));
  int R::* pr = px;
  return pr != 0;
}
