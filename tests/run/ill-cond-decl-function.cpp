// expect: ill-formed
// [stmt.pre]/4: the declarator of a condition shall not specify a function
int main() { if (int f() = 0) return 1; return 0; }
