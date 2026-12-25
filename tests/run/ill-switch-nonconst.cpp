// expect: ill-formed
// [stmt.switch]/2: a case label is a constant expression
int main() { int v = 1; switch (1) { case v: return 1; } return 0; }
