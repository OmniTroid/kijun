// expect: exit 0
// [class.temporary]/6, [except.ctor]/3, [except.throw]/3: an exception leaving the initialization of the exception
// object destroys the temporary its reference member extended, the exception object not being constructed, before the
// handler of that exception
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int f() { throw 5; }
struct T2 { const M& m; int k; };
int main() {
  try { throw T2{M{1}, f()}; } catch (int) { putchar('c'); } catch (const T2&) { putchar('d'); }
  putchar('\n');
  return 0;
}
