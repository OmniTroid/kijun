// expect: ill-formed
// [dcl.fct.def.general]/2: a function is defined only in namespace or class scope; a deleted definition is a function
// definition ([dcl.fct.def.delete]/1)
int main() { void g() = delete; return 0; }
