// expect: ill-formed: line 5: the destructor of 'T' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.dtor]/7)
// [dcl.fct.def.default]/5, [class.dtor]/7: a destructor explicitly defaulted after its first declaration that would be defined as deleted (a member whose destructor is deleted) (S86)
struct M { ~M() = delete; };
struct T { M m; ~T(); };
T::~T() = default;
int main() {}
