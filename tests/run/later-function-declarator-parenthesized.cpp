// expect: not in the reference yet
// [dcl.meaning.general]/8: a function declarator in redundant parentheses, `int (h());`, declares the function h; called
// ill-formed before S92 ("expected ')'", a bug)
int (h());
int h() { return 0; }
int main() { return h(); }
