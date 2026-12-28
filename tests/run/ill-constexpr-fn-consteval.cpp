// expect: ill-formed
// [dcl.spec.general]/2: at most one of constexpr, consteval and constinit
constexpr consteval int f() { return 1; }
int main() { return 0; }
