// expect: exit 2
// [dcl.fct.def.delete]/2's note: for an overload set, only the function selected by overload resolution is referenced, so a
// deleted function that is not selected makes no program ill-formed (S86)
void f(int) = delete;
int f(long) { return 2; }
int main() { return f(1L); }
