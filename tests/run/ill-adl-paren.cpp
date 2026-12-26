// expect: ill-formed
// [basic.lookup.argdep]/1: the postfix-expression (f) is not an unqualified-id, so argument-dependent
// lookup is not performed and f is not declared (the example of /1)
namespace N { struct S { }; void f(S) { } }
void g() {
  N::S s;
  f(s);
  (f)(s);
}
int main() { g(); return 0; }
