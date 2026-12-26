// [class.cdtor]/6, [expr.const.core]/2: in B's destructor, run before A's in D's destruction, a dynamic_cast
// of a pointer to its sibling A: undefined, so not a constant expression
struct A { virtual ~A() = default; constexpr A() {} };
struct B { const void* r = nullptr; A* a = nullptr; constexpr virtual ~B(); };
struct D : A, B { constexpr D() { a = this; } };
constexpr B::~B() { r = dynamic_cast<void*>(a); }
constexpr bool f() { D d; return true; }
static_assert(f());
int main() { return 0; }
