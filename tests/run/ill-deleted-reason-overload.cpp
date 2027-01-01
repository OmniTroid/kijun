// expect: ill-formed
// [dcl.fct.def.delete]/2: a call selecting a deleted function is ill-formed; the message has the text of its unevaluated-string (S89): overload resolution selects f(int)
void f(int) = delete("not int"); void f(long) {}
int main() { f(1); return 0; }
