// expect: exit 7
// [expr.typeid]/7's example: the type_info objects of D, const D and const D& are D's, for type-ids and for
// expressions; [over.match.oper]/3: == calls type_info::operator==, a member candidate, and != its rewritten
// candidate !(x == y)
#include <typeinfo>
class D { }; D d1; const D d2;
int main() {
  bool r = typeid(d1) == typeid(d2) && typeid(D) == typeid(const D) && typeid(D) == typeid(d2) && typeid(D) == typeid(const D&);
  bool s = typeid(int) != typeid(long) && !(typeid(int) != typeid(int)) && &typeid(int) == &typeid(int) && &typeid(D) == &typeid(d2);
  bool u = typeid(D) != typeid(D*) && typeid(int*) != typeid(const int*) && typeid(int) == typeid(const int&);
  return (r ? 1 : 0) + (s ? 2 : 0) + (u ? 4 : 0);
}
