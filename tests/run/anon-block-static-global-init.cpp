// expect: exit 12
// [basic.start.dynamic], [stmt.dcl]/3: a static anonymous union of a function called during the
// dynamic initialization of a global
int g() { static union { int n = 5; long l; }; return ++n; }
int x = g();
int main() { return x + g() - 1; }
