// expect: ill-formed
// [dcl.fct.def.delete]/2: a call selecting a deleted function is ill-formed; the message has the text of its unevaluated-string (S89)
void f() = delete("use g");
int main() { f(); return 0; }
