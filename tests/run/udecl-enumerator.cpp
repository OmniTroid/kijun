// expect: exit 0
// [namespace.udecl]/1: a using-declarator names an enumerator: of an unscoped enumeration of a namespace,
// by the namespace or by the enumeration ([dcl.enum]/12), and of a scoped enumeration, by the
// enumeration ([basic.lookup.qual.general]); at namespace and at block scope
namespace N {
  enum E { a = 1, b = 2 };
  enum class F { c = 4, d = 8 };
}
enum class G { e = 16 };
using N::a;
using N::E::b;
using N::F::c;
using G::e;
int main() {
  using N::F::d;
  N::E x = b;
  N::F y = c;
  G z = e;
  return (a + x + (int)y + (int)d + (int)z == 31) ? 0 : 1;
}
