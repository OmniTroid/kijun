// expect: exit 0
// [dcl.ref]/6: a reference to a parameter destroyed when its function exits ([expr.call]/7), returned and bound, never read
int& self(int x) { int& q = x; return q; }
int main() { int& v = self(1); (void)v; return 0; }
