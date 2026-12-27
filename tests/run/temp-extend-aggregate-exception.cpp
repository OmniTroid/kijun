// expect: exit 0
// [class.temporary]/6, [except.ctor]/2: an exception leaving an aggregate initialization destroys the temporaries its
// reference members extended, before the handler (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T2 { const M& a; const M& b; };
M th() { throw 5; }
int main() {
  try { T2 t{M{1}, th()}; putchar('x'); } catch (int) { putchar('c'); }
  putchar('\n');
  return 0;
}
