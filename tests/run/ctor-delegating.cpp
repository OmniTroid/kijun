// expect: exit 7
// A delegating constructor runs its target, then its own body ([class.base.init]/6); the
// members are initialized in declaration order whatever the order of the mem-initializers
// (/15); output shows the order
extern "C" int putchar(int);
int note(int c) { putchar(c); return c; }
struct S {
  int a, b, c;
  S(int x) : c(note('c')), b(note('b')), a(note(x)) { note('!'); }
  S() : S('a') { note('d'); }
};
int main() {
  int r = 0;
  S s;
  putchar('\n');
  if (s.a == 'a' && s.b == 'b' && s.c == 'c') r += 1;
  S t('A');
  putchar('\n');
  if (t.a == 'A') r += 2;
  S arr[2];
  putchar('\n');
  if (arr[1].c == 'c') r += 4;
  return r;
}
