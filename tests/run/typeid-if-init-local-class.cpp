// expect: exit 0
// [stmt.if]/3, S37's local entities: a class defined in an if statement's init-statement is a local class of the function, its
// type_info object's name the Itanium <local-name> (component 12's policy, as Clang and GCC name it)
#include <typeinfo>
extern "C" int putchar(int);
void pr(const char* n) { while (*n) putchar(*n++); putchar(' '); }
int main() {
  if (struct L { int v; } l{1}; l.v) pr(typeid(L).name());
  switch (enum K { k0 } k = k0; k) { default: pr(typeid(K).name()); }
  putchar('\n');
  return 0;
}
