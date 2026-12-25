// expect: exit 0
// [class.base.init]/2, /5, /7: a mem-initializer for a member of an anonymous union member
// direct-initializes it, from an expression-list or a braced-init-list ([dcl.init.general]/16,
// [dcl.init.list]/3), of a class type with a user-provided constructor, const, in a constructor
// defined in its class or outside it; two constructors initialize different members of the union;
// /15: in the order of declaration, the anonymous union member at its place among the members
extern "C" int putchar(int);
int f(int c) { putchar(c); return c; }
struct P { int v; P(int x) : v(x * 2) {} };
struct S {
  int x;
  union { int a; char b; P p; const long c; };
  int y;
  S() : y(f('y')), a(f('a')), x(f('x')) {}
  S(char k) : b{k} { x = 0; y = 0; }
  S(int k, int) : p(k), x(1), y(2) {}
  S(long k);
};
S::S(long k) : x(f('l')), c{k}, y(f('m')) {}
int main() {
  putchar('\n');
  S s1;
  putchar('\n');
  S s2('q');
  S s3(21, 0);
  S s4(7L);
  putchar('\n');
  if (s1.a != 'a' || s1.x != 'x' || s1.y != 'y') return 1;
  if (s2.b != 'q') return 2;
  if (s3.p.v != 42 || s3.x != 1 || s3.y != 2) return 3;
  if (s4.c != 7) return 4;
  return 0;
}
