// expect: not in the reference yet: line 5: a new-expression of a type with new-extended alignment, whose allocation function has an alignment parameter ([basic.align]/3, [expr.new]/20), is not in the reference yet
// [expr.new]/20 (S77): a type whose alignment exceeds the default new alignment (16, DESIGN.md component 1) is allocated by
// operator new(std::size_t, std::align_val_t); the aligned allocation functions of new-expressions are not in the reference yet
struct alignas(32) S { int v = 3; };
int main() { S* p = new S; int r = p->v; delete p; return r - 3; }
