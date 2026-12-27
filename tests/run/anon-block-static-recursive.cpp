// expect: exit 4
// [stmt.dcl]/3: a static anonymous union in a recursive function, initialized once
int f(int d) { static union { int n = 0; char c; }; ++n; if (d > 0) return f(d - 1); return n; }
int main() { return f(3); }
