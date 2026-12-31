// expect: exit 0
// [class.dtor]/9, [expr.delete]/8, /9 (S78): as probe 1, the dynamic type with new-extended alignment: the delete-expression's
// deallocation function the one selected at D's virtual destructor, operator delete(void*, std::size_t, std::align_val_t)
struct B { int b = 1; constexpr virtual ~B() {} };
struct alignas(32) D : B { int d = 2; };
constexpr int f() { B* p = new D; int r = p->b; delete p; return r; }
static_assert(f() == 1);
int main() { return f() - 1; }
