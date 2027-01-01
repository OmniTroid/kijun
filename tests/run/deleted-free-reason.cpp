// expect: exit 4
// [dcl.fct.def.general]/1: `= delete ( unevaluated-string ) ;` for a function that is not a member (S86)
void f(int) = delete("use the long overload");
int f(long) { return 4; }
int main() { return f(1L); }
