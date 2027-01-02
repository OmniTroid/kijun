// expect: exit 0
// [dcl.meaning.general]/8 (S93; before, a stop; called ill-formed before S92, "expected ')'", a bug): a function
// declarator in redundant parentheses, `int (h());`, declares the function h
int (h());
int h() { return 0; }
int main() { return h(); }
