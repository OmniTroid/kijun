// expect: exit 1
// [basic.types.general]/9, [class.default.ctor]/4: a class with a virtual base class and no user-provided
// constructor has an implicitly defined default constructor, constexpr, so it is a literal type
struct V { int v = 1; };
struct D : virtual V { };
constexpr D d{};
int main() { return d.v; }
