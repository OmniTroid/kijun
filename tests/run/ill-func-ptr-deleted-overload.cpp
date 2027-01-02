// expect: ill-formed: line 5: the function 'd' is deleted
// [dcl.fct.def.delete]/2, [over.over]/2 (S92): the overload set's function the target selects is deleted ([dcl.fct.def.delete]/2's
// note: "For an overload set, only the function selected by overload resolution is referenced")
void d(int) = delete; void d(long) {}
int main() { void (*q)(int) = d; return 0; }
