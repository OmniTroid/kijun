// expect: exit 0
// [expr.typeid]/6, /7, [type.info]: name() of pointers, references (the referenced type), cv-qualified types
// (unqualified), pointers to data members, and the function types `T()` ([dcl.ambig.res]/2: a type-id), with
// the Itanium ABI's substitutions
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct D { int m; };
int main() {
  out(typeid(int*).name()); out(typeid(const int*).name()); out(typeid(int* const).name()); out(typeid(int**).name());
  out(typeid(const int* const*).name()); out(typeid(D*).name()); out(typeid(const D*).name()); out(typeid(D**).name());
  out(typeid(int*&).name()); out(typeid(const D* const&).name());
  out(typeid(int D::*).name()); out(typeid(const int D::*).name()); out(typeid(int D::**).name()); out(typeid(D* D::*).name());
  out(typeid(D()).name()); out(typeid(int()).name()); out(typeid(D*()).name()); out(typeid(const D*(void)).name());
  return 0;
}
