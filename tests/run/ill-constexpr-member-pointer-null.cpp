// expect: ill-formed
// [expr.mptr.oper]/6: `E1.*E2` with the null member pointer value has undefined behavior
struct S { int a; int b; };
constexpr S s{1, 2};
constexpr int S::* pm = nullptr;
static_assert(s.*pm == 0);
int main() { return 0; }
