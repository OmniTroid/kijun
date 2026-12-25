// expect: ill-formed
// [dcl.init.list]/7: bool is an integer type
int main() { bool b{1.0}; return b; }
