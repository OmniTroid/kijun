// expect: not in the reference yet
// [expr.new], [expr.delete]: a new-expression and a delete-expression
int main() { int* p = new int(3); int v = *p; delete p; return v; }
