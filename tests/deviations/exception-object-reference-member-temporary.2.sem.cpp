// expect: exit 0
// [class.temporary]/6, [except.handle]/15: a handler's variable copied from the exception object refers to the same
// temporary, which persists for the exception object's lifetime (S45)
int n = 0;
struct M { int v; ~M() { n++; } };
struct T0 { const M& m; };
int main() {
  try { throw T0{M{2}}; } catch (T0 t) { return n + (t.m.v - 2); }
}
