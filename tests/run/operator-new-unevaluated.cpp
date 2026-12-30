// expect: exit 0
// [expr.sizeof]/1, [expr.context]/1 (S67): a call of operator new in an unevaluated operand allocates nothing
int main() { return sizeof(operator new(4)) == sizeof(void*) ? 0 : 1; }
