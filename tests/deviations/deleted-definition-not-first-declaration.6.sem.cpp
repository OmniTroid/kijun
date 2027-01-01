// expect: ill-formed
// [dcl.fct.def.delete]/4, [dcl.meaning.general]/3: a deleted definition by a qualified name redeclares the function
namespace N { void f(); }
void N::f() = delete;
int main() { return 0; }
