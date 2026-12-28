// expect: not in the reference yet
// [dcl.constexpr]/2, [expr.const.imm]: an immediate function (S51: "an immediate function is not in the reference yet")
consteval int f() { return 3; }
int main() { return f(); }
