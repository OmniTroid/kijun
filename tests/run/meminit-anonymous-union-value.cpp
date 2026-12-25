// expect: exit 9
// [class.base.init]/7: `a()` and `p{}` value-initialize the member of the anonymous union member
// ([dcl.init.general]/9: zero for a scalar; for a class whose default constructor is not
// user-provided, zero-initialization first), and `q{}` calls the user-provided default constructor
struct P { int v; int w; };
struct Q { int v; Q() : v(9) {} };
struct S {
  union { int a; P p; Q q; };
  S(int) : a() {}
  S(char) : p{} {}
  S() : q{} {}
};
int main() {
  S s1(1), s2('c'), s3;
  return s1.a + s2.p.v + s2.p.w + s3.q.v;
}
