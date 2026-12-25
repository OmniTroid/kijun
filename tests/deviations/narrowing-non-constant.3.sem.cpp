// expect: ill-formed
// [dcl.init.list]/7: pointer to bool
int main() { int x = 0; bool b{&x}; return b; }
