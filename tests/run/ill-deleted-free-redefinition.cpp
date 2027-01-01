// expect: ill-formed: line 4: redefinition of 'f'
// [basic.def.odr]/1 ([dcl.fct.def.delete]/4's note): a definition after the deleted definition is a second definition (S86)
void f() = delete;
void f() {}
int main() {}
