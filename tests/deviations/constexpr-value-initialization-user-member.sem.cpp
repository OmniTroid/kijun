// expect: exit 2
// [dcl.init.general]/9, [class.default.ctor]/4, [dcl.constexpr]/6: `T()` of an aggregate whose member's default constructor is a
// user-provided constexpr constructor zero-initializes T and then default-initializes it by its implicitly defined default
// constructor, which is constexpr: a constant expression (S85)
struct S { int k; constexpr S() : k(2) {} };
struct T { S s; int k; };
int main() { constexpr T t = T(); return t.s.k + t.k; }
