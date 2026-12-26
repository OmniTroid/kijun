// expect: exit 1
// [except.handle]/10: inside a handler, another exception thrown and caught is the currently handled
// one while its handler is active; then `throw;` rethrows the outer one ([expr.throw]/3), whose
// exception object is destroyed when the outer handler exits ([except.throw]/4).
extern "C" int putchar(int);
struct E { int k; E(int k) : k(k) { putchar('+'); putchar('0' + k); } E(const E& o) : k(o.k) { putchar('c'); } ~E() { putchar('-'); putchar('0' + k); } };
int f() {
  try {
    try { throw E(1); }
    catch (E& a) {
      try { throw E(2); } catch (E& b) { putchar('b'); putchar('0' + b.k); }
      throw;
    }
  } catch (E& e) { putchar('o'); return e.k; }
  return 0;
}
int main() { int r = f(); putchar('|'); return r; }
