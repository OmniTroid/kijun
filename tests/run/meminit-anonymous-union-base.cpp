// expect: exit 12
// [class.base.init]/2, /15: in a class with a base class, the base class subobject is initialized
// first, then the members in declaration order, the anonymous union member among them with the member
// its mem-initializer designates
extern "C" int putchar(int);
int f(int c) { putchar(c); return c; }
struct B { int n; B(int k) : n(f(k)) {} };
struct D : B {
  union { int a; char b; };
  int z;
  D() : z(f('z')), b(f('b')), B('B') {}
};
int main() {
  D d;
  putchar('\n');
  return d.b - 'b' + d.n - 'B' + d.z - 'z' + 12;
}
