// expect: exit 6
// [stmt.pre]/1, [stmt.for]/1: a for statement's condition that declares a variable (S79; before, both tools called it
// ill-formed, "expected '('", parsing the condition as an expression only)
int main() { int s = 0; for (int i = 0; int k = 3 - i; ++i) s += k; return s; }
