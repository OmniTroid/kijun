// the constant evaluation (automatic storage): Clang 21.1.8 rejects, GCC 16.2.0 accepts; kijun: ill-formed.
struct A { int x, y; };
constexpr int f() { A a; a.x = 0; A b = a; return b.x; }
static_assert(f() == 0);
int main() { return 0; }
