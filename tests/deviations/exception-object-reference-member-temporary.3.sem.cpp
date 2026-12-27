// expect: exit 0
// [class.temporary]/6, [except.throw]/4: with a handler of ..., the temporary persists to the handler's exit, and is
// destroyed when the exception object is (S45)
int n = 0;
struct M { int v; ~M() { n++; } };
struct T0 { const M& m; };
int main() {
  int seen = 9;
  try { throw T0{M{3}}; } catch (...) { seen = n; }
  return seen + (n - 1);
}
