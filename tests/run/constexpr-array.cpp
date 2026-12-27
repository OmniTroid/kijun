// expect: exit 22
// [dcl.constexpr]/6: constexpr arrays, their elements const ([basic.type.qualifier]/3) and usable in constant
// expressions ([expr.const.init]/7): a bit-field width and enumerators, with an omitted bound ([dcl.array])
constexpr int a[3] = {1, 2, 3};
constexpr int c[] = {4, 5};
constexpr char s[] = "abc";
constexpr int m[2][2] = {{1, 2}, {3, 4}};
struct B { int f : a[2]; };
enum E { e1 = c[1] + m[1][0], e2 = s[2] - 'a' };   // 8, 2
int main() {
  B b{};
  b.f = 3;
  return e1 + e2 + b.f + a[0] + c[0] + m[1][1] + (int)sizeof c / 4 - 2;   // 8 + 2 + 3 + 1 + 4 + 4 + 2 - 2
}
