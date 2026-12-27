// expect: ill-formed
// [dcl.constexpr]/1: a non-static data member is not a variable
struct S { constexpr int a = 1; };
int main() { return 0; }
