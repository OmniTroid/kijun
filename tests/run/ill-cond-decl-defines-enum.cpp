// expect: ill-formed
// [stmt.pre]/4: the decl-specifier-seq of a condition shall not define an enumeration
int main() { while (enum E { a, b } e = a) {} return 0; }
