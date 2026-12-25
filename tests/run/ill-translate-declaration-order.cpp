// expect: ill-formed
// [lex.phases]/1, phase 7, DESIGN.md component 3: each declaration is analyzed as soon as it is
// parsed, so the initializer of `a` ([conv.ptr]/1: 1 is not a null pointer constant) is diagnosed
// before the default argument of `f`, not in the reference yet, is parsed
int* a = 1;
int f(int x = 3) { return x; }
int main() { return f(); }
