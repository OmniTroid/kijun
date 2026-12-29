// expect: exit 0
// [expr.const.core]/9's example: a reference not usable in constant expressions is treated as binding to an unspecified
// object, so a non-virtual member function called on it that reads nothing, through it and through a pointer to it, and a
// virtual call on a temporary, are constant expressions (S56)
struct Swim {
  constexpr int phelps() { return 28; }
  virtual constexpr int lochte() { return 12; }
  int coughlin = 12;
};
constexpr int how_many(Swim& swam) { Swim* p = &swam; return (p + 1 - 1)->phelps(); }
void splash(Swim& swam) {
  static_assert(swam.phelps() == 28);
  static_assert((&swam)->phelps() == 28);
  static_assert(how_many(swam) == 28);
  static_assert(Swim().lochte() == 12);
}
int main() { Swim s; splash(s); return 0; }
