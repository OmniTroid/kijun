// expect: exit 0
// [expr.const.core]/2 (S78): new-expressions and delete-expressions of types with new-extended alignment within a constant
// evaluation as S63's and S64's: the aligned forms are replaceable global allocation functions, the storage deallocated within
// the evaluation
struct alignas(32) S { int v = 3; };
struct alignas(64) T { int v = 4; constexpr ~T() {} };
constexpr int f() { S* p = new S; int r = p->v; delete p; return r; }
constexpr int g() { T* p = new T[2]; int r = p[1].v; delete[] p; return r; }
static_assert(f() == 3);
static_assert(g() == 4);
int main() { return f() + g() - 7; }
