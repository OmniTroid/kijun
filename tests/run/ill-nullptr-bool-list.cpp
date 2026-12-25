// expect: ill-formed
// [dcl.init.general]/15: copy-list-initialization is not direct
int main() { bool b = {nullptr}; return b; }
