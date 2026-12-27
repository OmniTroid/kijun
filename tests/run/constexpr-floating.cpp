// expect: exit 7
// [dcl.constexpr]/6, [expr.const.init]/7: constexpr variables of floating-point type, usable in constant
// expressions: other constexpr initializers, and a list-initialization that narrows only from a value it
// cannot represent ([dcl.init.list]/7.2)
constexpr double d = 1.5;
constexpr float f = 2.5f;
constexpr double e = d * 2 + f;      // 5.5
float g{e};                          // a constant whose value float represents: not narrowing
int main() {
  constexpr double h = e / 2;        // 2.75
  float k{h};
  return (int)(e + g + h + k) - 9;   // 5.5 + 5.5 + 2.75 + 2.75 = 16.5
}
