// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/7 (S63): default-initialization of a const int, which is not const-default-constructible
int main() { const int* p = new const int; delete p; return 0; }
