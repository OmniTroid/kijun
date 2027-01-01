// expect: ill-formed
// [dcl.fct.def.delete]/2: a call selecting a deleted function is ill-formed; the message has the text of its unevaluated-string (S89): the text is the string's code units, its simple-escape-sequences evaluated, as the static_assert-message's
void f() = delete("a \"quoted\" \\ text\n");
int main() { f(); return 0; }
