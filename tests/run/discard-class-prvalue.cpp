// expect: exit 0
// A discarded-value expression of class type is materialized ([expr.context]/2): its temporary
// is destroyed at the end of the full-expression ([class.temporary]/4). Discarded-value
// expressions: an expression statement ([stmt.expr]/1), the left operand of a comma
// ([expr.comma]/1), the iteration expression of a for statement ([stmt.for]/1 makes it an
// expression statement), the object
// expression of a static member ([expr.ref]/2), and the operand of a cast to void
// ([expr.static.cast]/4). Semantic analysis applies the conversion; the machine no longer creates
// temporaries of its own.
extern "C" int putchar(int);
struct T {
  char c;
  T(char x) : c(x) { putchar('+'); putchar(c); }
  ~T() { putchar('-'); putchar(c); }
  static int s;
  static int f() { putchar('f'); return 1; }
};
int T::s = 2;
T make(char c) { return T(c); }
int main() {
  T('a'); putchar('\n');
  make('b'); putchar('\n');
  int r = (T('c'), 1); putchar('\n');
  for (int i = 0; i < 1; make('d')) i++;
  putchar('\n');
  r += make('e').s; putchar('\n');
  r += make('g').f(); putchar('\n');
  (void)T('h'); putchar('\n');
  static_cast<void>(make('i')); putchar('\n');
  (r ? T('j') : T('k')); putchar('\n');
  return r == 4 ? 0 : 1;
}
