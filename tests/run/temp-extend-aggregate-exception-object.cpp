// expect: exit 0
// [class.temporary]/6, [except.throw]/3, /4: the exception object's reference member bound to a temporary, which
// persists for the exception object's lifetime, to the handler's exit (S45; before, not in the reference yet). The
// handler does not observe the temporary: Clang and GCC destroy it before the handler (catalogue
// exception-object-reference-member-temporary), and the output is the same
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() {
  try { throw T0{M{1}}; } catch (const T0&) { }
  putchar('\n');
  return 0;
}
