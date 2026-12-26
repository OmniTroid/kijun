// expect: exit 0
// [type.info]: before is a strict collation order of the types (irreflexive and asymmetric here, for types with
// external linkage; the order itself is the implementation's), hash_code is equal for type_info objects that
// compare equal; name() of objects that compare equal is one string
#include <typeinfo>
struct D {}; struct E {};
int main() {
  const std::type_info& a = typeid(D); const std::type_info& b = typeid(E); const std::type_info& c = typeid(int);
  bool r = !a.before(a) && a.before(b) != b.before(a) && a.before(c) != c.before(a) && b.before(c) != c.before(b);
  bool s = a.hash_code() == typeid(const D&).hash_code() && c.hash_code() == typeid(int).hash_code();
  bool t = a.name() == typeid(D).name();
  return (r ? 0 : 1) + (s ? 0 : 2) + (t ? 0 : 4);
}
