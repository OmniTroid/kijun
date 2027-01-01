// expect: exit 0
// [class.bit]/1, /4, [expr.const.core] (S82): constant evaluation holds a bit-field wider than its type at its type's values
// (`bitVals`, `Layouts.valueWidth`), in a constexpr object and in a constexpr function's assignments
enum class EU : unsigned char { a = 1, b = 200 };
struct S { int x : 40; unsigned char c : 12; EU e : 12; long l : 100; char z; };
constexpr S s{-1, 255, EU::b, -7, 1};
static_assert(s.x == -1 && s.c == 255 && s.e == EU::b && s.l == -7 && s.z == 1);
constexpr int g() { S t{}; t.x = 2147483647; t.c = 300; return t.x - t.c; }
static_assert(g() == 2147483647 - 44);
constexpr long h() { S t{}; t.l = 9223372036854775807L; t.x = -2147483647 - 1; ++t.c; return t.l + t.x + t.c; }
static_assert(h() == 9223372036854775807L - 2147483647 - 1 + 1);
constexpr S m = s;
enum E { k = s.c };
static_assert(k == 255 && m.x == -1);
S n = s;
int main() { return n.x + n.z + (g() == 2147483603 ? 0 : 9); }
