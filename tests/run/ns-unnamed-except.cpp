// expect: exit 0
// [except.handle]/3, [namespace.unnamed]/1: an exception object of a class of an unnamed namespace is
// caught by a handler naming the class, found through the implicit using-directive
namespace { struct E { int v; }; }
int f() { throw E{7}; }
int main() {
  try { f(); } catch (E& e) { return e.v == 7 ? 0 : 1; }
  return 2;
}
