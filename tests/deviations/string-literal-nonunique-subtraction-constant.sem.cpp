// expect: ill-formed
// [expr.add]/5, [lex.string]/9, [expr.const.core]/2: the two evaluations of the string-literal may give two objects, and
// then the subtraction of pointers into different array objects has undefined behavior: not a core constant expression
// (S54; before, the reference took them for one array and gave 0). GCC accepts it (catalogue entry
// string-literal-nonunique-subtraction-constant).
static_assert("foo" - "foo" == 0);
int main() { return 0; }
