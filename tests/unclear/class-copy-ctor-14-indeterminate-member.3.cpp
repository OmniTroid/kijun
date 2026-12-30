// the constant evaluation (dynamic storage): Clang 21.1.8 rejects ("static assertion expression is not an integral constant
// expression"), GCC 16.2.0 accepts; kijun: ill-formed (catalogue constexpr-trivial-copy-indeterminate-member).
// the copy in a constant evaluation
struct A { int x, y; };
constexpr int f() { A* p = new A; p->x = 0; A b = *p; int r = b.x; delete p; return r; }
static_assert(f() == 0);
int main() { return 0; }
