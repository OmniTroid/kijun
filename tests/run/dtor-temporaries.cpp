// expect: exit 7
// Temporaries are destroyed at the end of their full-expression, in the reverse order of their
// construction ([class.temporary]/4, /8); one bound to a reference lives as long as it (/6);
// a parameter with a destructor is destroyed at the end of the full-expression of the call
// (implementation-defined, [expr.call]/7, as Clang and GCC do); a prvalue returned or used to
// initialize an object is not a temporary ([dcl.init.general]/16.6.1)
extern "C" int putchar(int);
struct T {
  char c;
  T(char x) : c(x) { putchar('+'); putchar(c); }
  T(const T& o) : c(o.c) { putchar('='); putchar(c); }
  ~T() { putchar('-'); putchar(c); }
  int get() const { return c; }
};
T make(char c) { return T(c); }
int take(T t) { putchar('|'); return t.c; }
int both(const T& a, const T& b) { putchar('|'); return a.c + b.c; }
int main() {
  int r = 0;
  if (make('m').get() == 'm') r += 1;
  putchar('\n');
  int s = (T('a'), T('b'), 0);   // the operands of a comma are sequenced ([expr.comma]/1)
  putchar('\n');
  if (take(T('p')) == 'p') r += 2;
  putchar('\n');
  T x = make('x');
  T y = T('y');
  s = both(x, T('b'));
  putchar('\n');
  {
    const T& ref = T('r');
    putchar('.');
    if (ref.get() == 'r' && s == 'x' + 'b') r += 4;
  }
  putchar('\n');
  T('d');
  putchar('\n');
  return r;
}
