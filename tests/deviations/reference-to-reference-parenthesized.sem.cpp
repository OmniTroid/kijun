// expect: ill-formed
// [dcl.ref]/5, /7: `int& (&r)` declares a reference to a reference (the parentheses do not alter the binding,
// [dcl.meaning.general]), which no typedef-name denotes, so reference collapsing does not apply (S90)
int main() { int i = 2; int& (&r) = i; return r - 2; }
