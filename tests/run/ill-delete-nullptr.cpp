// expect: ill-formed
// [expr.delete]/1 (S63): nullptr is of type std::nullptr_t, no pointer type ([basic.fundamental]/15)
int main() { delete nullptr; return 0; }
