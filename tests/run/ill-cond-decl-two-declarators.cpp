// expect: ill-formed
// [stmt.pre]/1: a condition-declaration has one declarator
int main() { if (int x = 1, y = 2) return x + y; return 0; }
