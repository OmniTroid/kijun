// expect: ill-formed
// [expr.call]/15, [class.mem.general]/11: a call of a function whose return type is the class S, in
// the definition of S, is a prvalue of a class type incomplete there; not in a decltype operand, so
// ill-formed even in `sizeof`
struct S { int a; static S make(); static const int n = sizeof(S::make()); };
int main() { return 0; }
