// expect: exit 0
// [class.bit]/1, [class.union.general]/3 (S82; MODEL.md 10's S82 [D]): a bit-field wider than its type as a union member, laid out
// as the sole member of a class (aligned for the ABI's T'), holding its type's values; and the tail padding of a base class that is
// not POD for the purpose of layout (a user-provided constructor), where a derived class's member goes after the wide bit-field's
// last byte, as Clang 21 and GCC 16 place it
union U { int x : 40; char c; unsigned short s : 20; };
struct NB { NB() {} int x : 40; };
struct ND : NB { char d; };
union NU { ND n; char b[16]; };
int main() {
  static_assert(sizeof(U) == 8 && alignof(U) == 4);
  static_assert(sizeof(NB) == 8 && sizeof(ND) == 8);
  U u{-3};
  if (u.x != -3) return 1;
  u.s = 70000;
  if (u.s != 4464) return 2;
  u.x = 2147483647;
  if (u.x != 2147483647) return 3;
  NU v{};
  if (static_cast<void*>(&v.n.d) != static_cast<void*>(&v.b[5])) return 4;
  v.n.x = -1; v.n.d = 7;
  if (v.n.x != -1 || v.n.d != 7) return 5;
  return 0;
}
