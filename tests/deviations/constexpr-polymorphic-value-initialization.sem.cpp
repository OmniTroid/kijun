// expect: exit 0
// [dcl.constexpr]/6, [basic.types.general]/9, [class.default.ctor]/4: a polymorphic class whose implicitly defined
// default constructor is constexpr is a literal type, and value-initialization is a constant initialization
struct B { virtual int f() const { return 0; } int x; };
constexpr B b{};
int main() { return b.x + b.f(); }
