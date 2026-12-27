// expect: ill-formed
// [basic.types.general]/9: a member of a type that is not literal
struct M { ~M() {} };
struct S { M m; int a; };
constexpr S s{};
int main() { return 0; }
