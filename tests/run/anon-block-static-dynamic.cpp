// expect: exit 21
// [stmt.dcl]/3: a static anonymous union whose default member initializer is not a constant expression,
// initialized the first time control passes through its declaration
int k = 0;
int g() { return ++k * 10; }
int f() { static union { int n = g(); float x; }; return ++n; }
int main() { f(); int r = f(); return r + k * 10 - 1; }
