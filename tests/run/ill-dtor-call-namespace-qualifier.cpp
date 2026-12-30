// expect: ill-formed
// [basic.lookup.qual.general]/4 (S61): the nested-name-specifier of a destructor name nominates a type, not a namespace
namespace N { struct S { S() {} ~S() {} }; }
union U { N::S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.N::~S(); return 0; }
