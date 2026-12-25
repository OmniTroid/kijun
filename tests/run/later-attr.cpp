// expect: not in the reference yet
// [dcl.attr.grammar], [dcl.attr.nodiscard]: an attribute on a declaration
[[nodiscard]] int f() { return 1; }
int main() { return f(); }
