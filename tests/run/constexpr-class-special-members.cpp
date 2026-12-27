// expect: exit 21
// [dcl.constexpr]/6, [basic.types.general]/9: classes whose implicitly declared default and copy constructors
// and destructor are constexpr ([class.default.ctor]/4, [class.copy.ctor]/12, [class.dtor]/10): an aggregate with
// a default member initializer, a class with private members and no user-provided constructor, one with a
// member of class type; value-initialized, default-initialized (const-default-constructible,
// [dcl.init.general]/7) and copied, the copies usable in constant expressions
struct S { int a; int b = 4; };
constexpr S s{};
constexpr S t = s;
class C { int a = 2; public: int b = 3; int get() const { return a; } };
constexpr C c{};
constexpr C k;
constexpr C m = c;
struct M { int m = 3; };
struct N { M x; int y = 1; };
constexpr N n{};
constexpr N o(n);
enum E { e1 = t.b + m.b, e2 = o.x.m + o.y };   // 7, 4
int main() { return e1 + e2 + c.get() + k.get() + s.a + t.a + m.get() + n.x.m + 1; }   // 7 + 4 + 2 + 2 + 0 + 0 + 2 + 3 + 1
