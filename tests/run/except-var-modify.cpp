// expect: exit 15
// [except.handle]/16: a change to a handler's object does not change the exception object, which
// `throw;` rethrows ([expr.throw]/3); a change through a handler's reference does.
int f() {
  try {
    try { throw 1; } catch (int e) { e = 5; throw; }
  } catch (int e) { return e; }
  return 0;
}
int g() {
  try {
    try { throw 1; } catch (int& e) { e = 5; throw; }
  } catch (int e) { return e; }
  return 0;
}
int main() { return f() * 10 + g(); }
