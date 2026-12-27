// expect: exit 0
// [class.temporary]/6, [except.throw]/4: the temporary the exception object's reference member binds persists for
// the exception object's lifetime, at least to the handler's exit; the handler sees it not yet destroyed (S45)
int n = 0;
struct M { int v; ~M() { n++; } };
struct T0 { const M& m; };
int main() {
  try { throw T0{M{1}}; } catch (const T0& t) { return n + (t.m.v - 1); }
}
