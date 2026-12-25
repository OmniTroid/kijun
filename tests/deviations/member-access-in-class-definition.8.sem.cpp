// expect: exit 23
// [expr.ref]/5: `s.a` in a bit-field width ([class.bit]/1) and in a member enumerator's value
// ([dcl.enum]/5), constant expressions that read only the type
struct S { int a; static S s; unsigned w : sizeof(s.a); enum { N = sizeof(s.a) * 2 }; };
int main() { S x{}; x.w = 15; return x.w + S::N; }
