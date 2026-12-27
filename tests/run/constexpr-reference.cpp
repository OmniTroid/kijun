// expect: exit 12
// [dcl.constexpr]/6, [expr.const.init]/1, /3: constexpr references to an object with static storage duration and
// to a temporary whose lifetime is extended to the reference's ([class.temporary]/6), part of its constant
// initialization; a reference is not made const
int g = 4;
constexpr int& r = g;
constexpr const int& t = 5;
int main() {
  r = 7;
  return g + t;
}
