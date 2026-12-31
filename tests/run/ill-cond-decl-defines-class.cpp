// expect: ill-formed
// [stmt.pre]/4: the decl-specifier-seq of a condition shall not define a class
int main() { if (struct S { int v; } s = {1}) return 1; return 0; }
