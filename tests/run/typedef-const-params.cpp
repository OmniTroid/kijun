// expect: exit 0
// [dcl.fct]/5: top-level cv-qualifiers of parameter types are deleted from the function type, kept for the
// parameter in the body: `f(int)` and `f(CI)` declare one function, and the names of the type_info objects
// of local classes have parameter-type-lists without them (`Z1fiE1L`, `Pi` for `int* const`), as Clang
// and GCC name them
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
typedef const int CI;
typedef int* const CP;
struct S { int a; };
typedef const S CS;
int f(int x);
int f(CI x) { struct L {}; out(typeid(L).name()); return x; }
void g(CI*, CP, CS*, const CS&) { struct L {}; out(typeid(L).name()); }
void h(CS s) { struct L {}; out(typeid(L).name()); out(s.a == 1 ? "a" : "b"); }
struct T { int m(CI x) const { return x; } };
int main() {
  int x = 0;
  S s{1};
  CI r = f(1);
  g(&x, &x, &s, s);
  h(s);
  T t;
  return r + t.m(2) - 3;
}
