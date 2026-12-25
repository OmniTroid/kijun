// expect: ill-formed
// [dcl.pre]/6: a declaration that introduces no name
struct { int x; }; int main() { return 0; }
