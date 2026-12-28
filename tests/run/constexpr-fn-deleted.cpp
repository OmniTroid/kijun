// expect: exit 0
// [dcl.constexpr]/2, [dcl.fct.def.delete]: a constexpr constructor defined as deleted
struct S { constexpr S(int) = delete; S() {} };
int main() { S s; return 0; }
