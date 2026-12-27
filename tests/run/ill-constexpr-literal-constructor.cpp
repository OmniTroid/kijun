// expect: ill-formed
// [basic.types.general]/9: a class that is not an aggregate and whose only constructors are user-provided (not constexpr) is not a literal type
struct S { int a; S(int x) : a(x) {} };
constexpr S s(1);
int main() { return 0; }
