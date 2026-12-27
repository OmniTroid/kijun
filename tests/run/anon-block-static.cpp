// expect: exit 6
// [class.union.anon]/2, [stmt.dcl]/3: a static anonymous union in a block keeps its value across calls
int f() { static union { int n; float x; }; return ++n; }
int main() { f(); f(); return f() * 2; }
