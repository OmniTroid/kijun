// expect: exit 0
// [basic.start.static]/2, [stmt.dcl]/3: a block variable with static storage duration initialized by typeid of a
// constexpr automatic variable of a polymorphic class is constant-initialized (the type_info object has static storage
// duration), its value written as the address of the type_info object (Env.foldInit; S50)
#include <typeinfo>
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
const std::type_info* get() {
  constexpr D ld{};
  static const std::type_info* p = &typeid(static_cast<const B&>(ld));
  static bool same = typeid(static_cast<const B&>(ld)) == typeid(D);
  return same ? p : nullptr;
}
int main() { return get() == &typeid(D) && get() == &typeid(D) ? 0 : 1; }
