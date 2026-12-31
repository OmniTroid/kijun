// expect: ill-formed
// [stmt.pre]/1: a condition-declaration has a brace-or-equal-initializer
int main() { while (int x) {} return 0; }
