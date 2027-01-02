// expect: exit 3
// [expr.static.cast]/3 (S90): a bit-field lvalue cast to an rvalue reference: "the lvalue-to-rvalue conversion is applied to
// the bit-field and the resulting prvalue is used as the operand", so the reference binds a temporary holding its value,
// and a write through it leaves the bit-field unchanged
struct S { int b : 3; };
int main() { S s{2}; int&& r = static_cast<int&&>(s.b); r = 1; return r + s.b; }
