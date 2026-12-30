// expect: ill-formed
// [expr.new]/24, [dcl.init.list]/3.9 (S63): direct-list-initialization of an int from 1.5 narrows
int main() { int* p = new int{1.5}; delete p; return 0; }
