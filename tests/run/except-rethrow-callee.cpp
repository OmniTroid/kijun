// expect: exit 6
// [expr.throw]/3, [except.handle]/10: `throw;` in a function a handler calls rethrows the currently
// handled exception, which another handler then catches.
void again() { throw; }
int f() {
  try {
    try { throw 6; } catch (int) { again(); }
  } catch (int e) { return e; }
  return 0;
}
int main() { return f(); }
