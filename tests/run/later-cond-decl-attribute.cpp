// expect: not in the reference yet
// [stmt.pre]/1, [dcl.attr.grammar]: an attribute-specifier-seq other than alignment-specifiers in a condition-declaration
// (S79: stops)
int main() { if ([[maybe_unused]] int x = 1) return x - 1; return 0; }
