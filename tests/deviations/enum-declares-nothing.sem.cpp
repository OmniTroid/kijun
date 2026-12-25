// expect: ill-formed
// [dcl.pre]/6 (its example): a declaration that introduces no name
enum { }; int main() { return 0; }
