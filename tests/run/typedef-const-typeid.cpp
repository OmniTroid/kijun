// expect: exit 0
// [expr.typeid]/7: the type_info object of a cv-qualified type is that of the cv-unqualified type: of type
// aliases of const-qualified types (`i`, `1S`), beside pointers and pointers to members of const types
// (`PKi`, `PK1S`, `M1SKi`), a const pointer (`Pi`), an array of const elements (`A2_i`), and a class
// prvalue of type `const S`; `==` between them
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
typedef const int CI;
typedef int* const CP;
typedef CI A[2];
struct S { int a; };
typedef const S CS;
int main() {
  out(typeid(CI).name()); out(typeid(CP).name()); out(typeid(CI*).name()); out(typeid(A).name());
  out(typeid(CS).name()); out(typeid(const CS*).name()); out(typeid(CI S::*).name()); out(typeid(CS{1}).name());
  CS s{2};
  out(typeid(s).name());
  return (typeid(CI) == typeid(int)) + (typeid(CS) == typeid(S)) + (typeid(s) == typeid(S)) + (typeid(CI*) == typeid(int*)) - 3;
}
