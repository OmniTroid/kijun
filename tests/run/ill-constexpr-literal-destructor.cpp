// expect: ill-formed
// [dcl.constexpr]/6, [basic.types.general]/9: a class with a user-provided destructor, not constexpr, is not a literal type
struct S { int a; ~S() {} };
constexpr S s{1};
int main() { return 0; }
