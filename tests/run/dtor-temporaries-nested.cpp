// expect: exit 0
// [class.temporary]/11: of two temporaries destroyed at the end of one full-expression, the one
// initialized later is destroyed first. The temporary of `make('a')` is initialized before the one
// of `T(... + 1)` whose argument creates it, so "+a+b-b-a". The machine listed a temporary when
// it was created rather than when its initialization completed, and printed "-a-b".
extern "C" int putchar(int);
struct T {
  char c;
  T(char x) : c(x) { putchar('+'); putchar(c); }
  ~T() { putchar('-'); putchar(c); }
  int get() const { return c; }
};
T make(char c) { return T(c); }
int main() {
  int r = T(make('a').c + 1).get();
  putchar('\n');
  int s = (T('c'), T('d')).get();
  putchar('\n');
  return r == 'b' && s == 'd' ? 0 : 1;
}
