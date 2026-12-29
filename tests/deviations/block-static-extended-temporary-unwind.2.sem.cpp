// expect: exit 1
// [stmt.dcl]/3, [except.ctor]/2, [class.temporary]/6: as probe 1 for a block variable with static storage duration whose own
// reference member binds the temporary (S44).
int n = 0, d = 0;
struct S { int v; S(int x) : v(x) {} ~S() { d++; } };
struct P { const S& a; int b; };
int thr(int k) { if (n++ == 0) throw 1; return k; }
int f() { static P p{S(1), thr(2)}; return p.a.v + p.b; }
int main() { try { f(); } catch (int) {} f(); return d; }
