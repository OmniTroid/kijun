// expect: ill-formed
// [dcl.fct.def.delete]/2: a call selecting a deleted function is ill-formed; the message has the text of its unevaluated-string (S89)
struct S { S(int) = delete("no int"); S(long) {} };
int main() { S s(1); return 0; }
