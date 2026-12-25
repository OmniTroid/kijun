// expect: not in the reference yet
// [expr.cond]/2: two operands of type void give a prvalue of type void
void g() {}
int main() { true ? g() : g(); return 0; }
