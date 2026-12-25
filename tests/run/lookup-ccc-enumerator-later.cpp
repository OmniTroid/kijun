// expect: exit 15
// [class.mem.general]/7, [dcl.enum]/12: an enumerator of an unscoped member enumeration declared after
// a member function body is found in it
struct O {
  int f() { return k * 2 + E(1); }
  enum E { k = 7 };
};
int main() { O o; return o.f(); }
