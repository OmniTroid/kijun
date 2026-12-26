// expect: exit 201
// [except.ctor]/3: a subobject known to be initialized is destroyed though no initialization of its own
// appears: A's member u, default-initialized by a trivial default constructor, has a destructor to run when
// t's mem-initializer throws; an implicitly defined copy constructor ([class.copy.ctor]) whose copy of q
// throws destroys the copy of p.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } T(const T& o) : c(o.c) { if (c == 'y') throw 2; putchar('c'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct U { int k; ~U() { putchar('~'); putchar('u'); } };
struct A { U u; T t; A() : t('x') {} };
struct C { T p; T q; };
int main() {
  int r = 0;
  try { A a; } catch (int e) { r += e; putchar('!'); }
  putchar('|');
  T p('p'), y('q');
  y.c = 'y';
  try { C c1 = { p, y }; C c2 = c1; } catch (int e) { r += e * 100; putchar('!'); }
  putchar('|');
  return r % 256;
}
