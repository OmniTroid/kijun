// expect: exit 0
// [namespace.def.general]/7: the inline namespace set is transitive: O's members are used as members
// of M and of N
namespace N {
  inline namespace M {
    inline namespace O { int x = 7; }
  }
}
int main() { return N::x + N::M::x == 14 ? 0 : 1; }
