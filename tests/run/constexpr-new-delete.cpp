// expect: exit 3
// [expr.const.core]/2 (S63): a new-expression whose selected allocation function is a replaceable global allocation function
// and whose storage the delete-expression deallocates within the evaluation, which deallocates storage allocated within it
constexpr int f() { int* p = new int(3); int v = *p; delete p; return v; }
static_assert(f() == 3);
int main() { return f(); }
