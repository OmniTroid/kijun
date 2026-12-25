// expect: exit 5
// [dcl.fct.default]/5, [dcl.init.ref]/5: a default argument for const int& binds a temporary, which
// lives until the end of the full-expression containing the call ([class.temporary]/6)
int f(const int& r = 5) { return r; }
int main() { return f(); }
