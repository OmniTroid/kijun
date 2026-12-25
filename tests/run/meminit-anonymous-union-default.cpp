// expect: exit 15
// [class.base.init]/9: a member of an anonymous union with a default member initializer is not
// initialized from it when another member of that union is designated by a mem-initializer-id;
// /12: a mem-initializer for the member that has one wins, and its default member initializer is
// ignored: neither is evaluated (its side effects do not take place); without a mem-initializer
// for the union, its default member initializer initializes it
extern "C" int putchar(int);
int f(int c) { putchar(c); return c; }
struct S {
  union { int a = f('a'); char b; };
  int x = f('x');
  S() : b(5) {}
  S(int k) : a(k) {}
  S(char) {}
};
int main() {
  S s1;
  S s2(3);
  putchar('\n');
  S s3('c');
  putchar('\n');
  return s1.b + s2.a + (s3.a == 'a' ? 7 : 0);
}
