// expect: ill-formed
// [expr.const.core]/2, [expr.delete]/2 (S78): a single-object delete expression of an array new-expression's result of elements
// with new-extended alignment within a constant evaluation has undefined behavior
struct alignas(64) S { int v = 3; };
constexpr int f() { S* p = new S[2]; int r = p[1].v; delete p; return r; }
static_assert(f() == 3);
int main() {}
