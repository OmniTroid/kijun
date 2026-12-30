// expect: ill-formed
// [expr.delete]/1 (S63): the operand shall be of pointer to object type; f() is a void prvalue
void f() {}
int main() { delete f(); return 0; }
