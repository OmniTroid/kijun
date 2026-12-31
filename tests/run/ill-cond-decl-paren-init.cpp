// expect: ill-formed
// [stmt.pre]/1: a condition-declaration's initializer is a brace-or-equal-initializer, not a parenthesized expression-list
int main() { if (int x(3)) return x; return 0; }
