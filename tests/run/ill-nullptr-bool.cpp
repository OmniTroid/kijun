// expect: ill-formed
// [dcl.init.general]/15: std::nullptr_t becomes bool only in a direct-initialization
int main() { bool b = nullptr; return b; }
