// expect: exit 0
// [class.temporary]/6, [expr.throw]/3, [except.throw]/4: a rethrown exception keeps its exception object, so the
// temporary its reference member binds persists to the outer handler, for an exception object whose class has a
// destructor (S45)
int n = 0;
struct M { int v; ~M() { n++; } };
struct T0 { const M& m; };
int d = 0;
struct T1 { const M& m; ~T1() { d++; } };
int main() {
  try {
    try { throw T1{M{4}}; } catch (const T1&) { throw; }
  } catch (const T1& t) { return n + d + (t.m.v - 4); }
}
