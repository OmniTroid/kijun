// expect: exit 0
// [stmt.for]/1, [dcl.type.general]/2: a class defined after `const` in the init-statement of a for statement, in
// the for statement's own block scope (not in the reference before S40)
int main() { for (const struct S { int a; } s{1}; ;) { return s.a - 1; } }
