// expect: not in the reference yet
// [stmt.for]/1, [dcl.type.general]/2: a class defined after `const` in the init-statement of a for statement
// stops as one at the start of it does
int main() { for (const struct S { int a; } s{1}; ;) { return s.a - 1; } }
