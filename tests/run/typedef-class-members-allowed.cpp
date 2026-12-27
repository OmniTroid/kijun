// expect: exit 0
// [dcl.typedef]/5: an unnamed class with a typedef name for linkage purposes may declare non-static data
// members, member enumerations (their enumerators included, MODEL.md 14 [I]) and member classes, named and
// unnamed, anonymous unions ([class.mem.general]/6), unnamed bit-fields, which are no members
// ([class.mem.general]/4), and using-declarations and using-enum-declarations, which declare none
// ([class.mem.general]/4, [enum.udecl]/2); and the member classes satisfy the same
enum Color { red, green };
enum Shade { dark = 7 };
typedef struct {
  enum { e0, e1 } e;
  enum class K { k0, k1 } k;
  struct In { int i; } in;
  struct { int j; } anon;
  union { int u; float f; };
  int bits : 3;
  int : 2;
  int more : 1;
  using Shade::dark;
  using enum Color;
} T;
int main() {
  T t{T::e1, T::K::k1, {2}, {3}, {4}, 1, 0};
  if (t.e + (int)t.k + t.in.i + t.anon.j + t.u + t.bits + t.more != 1 + 1 + 2 + 3 + 4 + 1) return 1;
  if (T::green != green || T::red != 0 || T::dark != 7) return 2;
  T::In i{5};
  return i.i == 5 ? 0 : 3;
}
