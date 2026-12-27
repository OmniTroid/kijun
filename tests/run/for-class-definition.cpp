// expect: exit 6
// [stmt.for]/1, [stmt.pre]/1, [basic.scope.block]/1: a class or an enumeration defined in a for statement's
// init-statement, a simple-declaration, in the for statement's own block scope; after const too
int main() {
  int r = 0;
  for (struct S { int a; } s{1}; s.a < 3; s.a++) r += s.a;
  for (enum E { a, b } e = b; ;) { r += e; break; }
  for (const struct { int a; } c{2}; ;) { r += c.a; break; }
  return r;
}
