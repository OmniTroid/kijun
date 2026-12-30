// expect: exit 0
// [basic.lookup.qual.general]/4 (S61): the type-name after `~` names the lookup context (the object expression's class),
// cv-qualification ignored, under one of its lookups, types only: a typedef-name, one of a const type, a member typedef
// found by the search in the class only, the injected-class-name of a class no unqualified lookup finds, a name hidden by a
// variable, the qualified forms `T::~M`, `N::S::~S`, `::T::~T`, and a parenthesized destructor name ([expr.call]/4)
extern "C" int putchar(int);
namespace N { struct S { S() {} ~S() { putchar('n'); } }; }
struct T { T() {} ~T() { putchar('t'); } typedef T M; };
typedef T TT;
typedef const T CT;
union UT { T t; int i; UT() : t() {} ~UT() {} };
union US { N::S s; int i; US() : s() {} ~US() {} };
int main() {
  { UT u; u.t.~TT(); }
  { UT u; u.t.~CT(); }
  { UT u; u.t.~M(); }
  { UT u; u.t.T::~M(); }
  { UT u; int T = 1; u.t.~T(); u.i = T; }
  { UT u; u.t.::T::~T(); }
  { UT u; (u.t.~T)(); }
  { US u; u.s.~S(); }
  { US u; u.s.N::S::~S(); }
  return 0;
}
