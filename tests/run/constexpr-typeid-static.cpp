// expect: exit 0
// [type.info]: operator== of the type_info objects of typeid of type-ids and of expressions that are not glvalues of a
// polymorphic class, in constant expressions: the same type, cv-qualifiers and references dropped ([expr.typeid]/6, /7)
// (S50; before, not in the reference yet)
#include <typeinfo>
struct S { int v; };
enum class K { a };
static_assert(typeid(int) == typeid(int));
static_assert(typeid(int) != typeid(long));
static_assert(typeid(const int&) == typeid(int));
static_assert(typeid(S) == typeid(const S));
static_assert(typeid(S{1}) == typeid(S));
static_assert(typeid(int*) != typeid(const int*));
static_assert(typeid(K::a) == typeid(K));
static_assert(!(typeid(char) == typeid(signed char)));
enum E { e1 = typeid(int) == typeid(int), e2 = typeid(int) != typeid(unsigned) };
static_assert(e1 == 1 && e2 == 1);
int main() {
  switch (1) {
    case typeid(S) == typeid(S): return 0;
  }
  return 1;
}
