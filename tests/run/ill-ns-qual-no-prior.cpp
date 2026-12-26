// expect: ill-formed
// [dcl.meaning.general]/3: a qualified declarator-id corresponds to declarations nominable in the
// namespace it nominates; N::g is not declared there (its example: g() is not yet a member of V)
namespace N { void f(); }
void N::f() { }
void N::g() { }
int main() { return 0; }
