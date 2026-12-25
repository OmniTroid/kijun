// expect: ill-formed
// [over.match.copy]/1: copy-initialization does not use an explicit constructor
struct S { explicit S(int) {} }; int main() { S s = 1; return 0; }
