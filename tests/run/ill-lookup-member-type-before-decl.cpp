// expect: ill-formed
// [class.member.lookup]/3, [basic.lookup.general]/2: outside a complete-class context a search of the
// class scope finds only members declared before, so `T` in a member declaration is not found
struct C {
  T f();
  typedef int T;
};
int main() { return 0; }
