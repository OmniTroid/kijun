// expect: exit 0
// [dcl.typedef]/4, [type.info]: the names of the type_info objects of classes and enumerations defined after
// `const` in typedef declarations: a named one by its name (`1S`, `1E`); an unnamed member one has no
// typedef name for linkage purposes (its typedef-name is of type `const C`), so it is numbered with the
// class's other unnamed members (`N1OUt_E`, `N1OUt0_E`, `N1OUt1_E`), as Clang and GCC name them, beside one
// with a typedef name for linkage purposes (`N1O1QE`)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
typedef const struct S { int a; } CS;
typedef const enum E { e0 } CE;
struct O {
  typedef const struct { int y; } NN;
  struct { int z; } k;
  typedef struct { int q; } Q;
  typedef struct { int w; } const NW;
};
int main() {
  out(typeid(CS).name()); out(typeid(CS*).name()); out(typeid(CE).name());
  out(typeid(O::NN).name()); out(typeid(O::NN*).name()); out(typeid(O::Q).name()); out(typeid(O::NW).name());
  O o;
  out(typeid(o.k).name());
  return 0;
}
