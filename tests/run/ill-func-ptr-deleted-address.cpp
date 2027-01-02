// expect: ill-formed: line 4: the function 'd' is deleted
// [dcl.fct.def.delete]/2 (S92): `&d` of a deleted function
void d() = delete;
int main() { void (*q)() = &d; return q == nullptr; }
