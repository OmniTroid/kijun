// expect: exit 111
// [except.ctor]/3: a designated initialization (b from its default member initializer), a temporary whose
// constructor's mem-initializer throws, and an array's copy-initialization from a braced list, terminated by
// exceptions: the subobjects whose initialization completed are destroyed, the last first.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct A { T a; T b = T('b'); T c; };
struct S { T s; T t; S(int) : s('s'), t('x') {} };
int f(S) { return 0; }
int main() {
  int r = 0;
  try { A x = { .a = T('a'), .c = T('x') }; } catch (int e) { r += e; putchar('!'); }
  putchar('|');
  try { f(S(1)); } catch (int e) { r += e * 10; putchar('!'); }
  putchar('|');
  try { T arr[3] = { T('p'), T('q') , T('x') }; } catch (int e) { r += e * 100; putchar('!'); }
  return r % 256;
}
