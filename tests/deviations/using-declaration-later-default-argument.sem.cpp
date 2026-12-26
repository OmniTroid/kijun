// expect: exit 0
// [namespace.udecl]/9 (note: default function arguments are considered), [dcl.fct.default]/12 (note):
// the default arguments of the declarations of N whose host scope is N's are available to a call
// through the using-declarator, those added by a later redeclaration in N included
namespace N { int f(int a, int b = 2); }
using N::f;
int g() { return f(1); }
namespace N { int f(int a = 5, int b); }
int N::f(int a, int b) { return a * 10 + b; }
int main() {
  return g() == 12 && f() == 52 ? 0 : 1;
}
