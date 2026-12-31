// expect: exit 0
// [expr.new]/20 (S78): a type whose alignment exceeds the default new alignment (16, DESIGN.md component 1) has new-extended
// alignment ([basic.align]/3): its new-expression passes std::align_val_t(alignof(T)) after the size, selecting operator
// new(std::size_t, std::align_val_t), without <new> its implicit declaration ([basic.stc.dynamic.general]/2 and its note);
// [expr.delete]/9 prefers operator delete(void*, std::size_t, std::align_val_t), passed the type's alignment (/10)
struct alignas(32) S { int v = 3; };
int main() { S* p = new S; int r = p->v; delete p; return r - 3; }
