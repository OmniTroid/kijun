// expect: exit 0
// [class.copy.ctor]/15: a copy of a constexpr object copies the values its bit-fields hold; a temporary's copy too
struct S { int a; unsigned b : 3; int c : 2; };
constexpr S s{1, 13, 3};
constexpr S t = s;
constexpr S u = S{2, 14, 2};
static_assert(t.b == 5 && t.c == -1 && u.b == 6 && u.c == -2);
struct T { S s; int w; };
constexpr T v{s, 4};
static_assert(v.s.b == 5 && T{S{0, 9, 1}, 0}.s.b == 1);
int main() { return t.b == 5 ? 0 : 1; }
