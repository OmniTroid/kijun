// expect: ill-formed
// [expr.const.core]/2 (S78): the storage a new-expression of a type with new-extended alignment allocated within the evaluation
// of a constant expression is not deallocated within it
struct alignas(32) S { int v = 3; };
constexpr int f() { S* p = new S; return p->v; }
static_assert(f() == 3);
int main() {}
