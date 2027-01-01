// expect: ill-formed: line 4: the function 'f' is deleted
// [dcl.fct.def.delete]/2: a call of a deleted function with an unevaluated-string (S86)
void f(int) = delete("use the long overload");
int main() { f(1); }
