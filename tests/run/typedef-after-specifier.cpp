// expect: exit 10
// [dcl.spec.general]/1, [dcl.typedef]/1: typedef after other decl-specifiers, the same typedef declaration as
// with typedef first (the alias of `const int` with its const, [dcl.typedef]/2): after const, after a type
// keyword, after both, after a type name, at namespace, block and class scope
const typedef int CI;
int typedef I;
const int typedef CJ;
struct S { int a; };
S typedef T;
S const typedef CS;
struct C { const typedef int K; int typedef L; K x = 1; L y = 2; };
int main() {
  long typedef LL;
  CI a = 1; I b = 2; CJ c = 1; T t{1}; CS u{1}; LL l = 1;
  C k;
  return a + b + c + t.a + u.a + (int)l + k.x + k.y;
}
