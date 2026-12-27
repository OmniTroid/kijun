// expect: ill-formed
// [dcl.spec.general]/2: at most one constexpr, one before and one after a type name ([dcl.spec.general]/1)
struct S { int a; };
constexpr S constexpr s{1};
int main() { return 0; }
