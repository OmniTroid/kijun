// expect: ill-formed: line 4: the function 'd' is deleted: no
// [dcl.fct.def.delete]/2 (S92): naming a deleted function to form a pointer to it, with the text of its unevaluated-string
void d() = delete("no");
void (*q)() = d;
int main() { return 0; }
