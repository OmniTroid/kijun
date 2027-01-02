// expect: ill-formed: line 4: the function 'd' is deleted
// [dcl.fct.def.delete]/2 (S92): a reference to a deleted function
void d() = delete;
int main() { void (&r)() = d; return 0; }
