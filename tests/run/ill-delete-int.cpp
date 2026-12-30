// expect: ill-formed
// [expr.delete]/1 (S63): the operand shall be a prvalue of pointer to object type, and 1 is an int
int main() { delete 1; return 0; }
